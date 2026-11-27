#include "masl.h"

#if defined(__APPLE__)
  #define GL_SILENCE_DEPRECATION
#endif
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#if defined(_WIN32)
  #include <fcntl.h>
  #include <io.h>
#endif

namespace fs = std::filesystem;

namespace {

// -----------------------------------------------------------------------------
// Minimal, zero-dependency PNG writer (uncompressed DEFLATE blocks + CRC32/Adler32)
// -----------------------------------------------------------------------------
uint32_t png_crc32(const uint8_t* data, size_t len) {
    static uint32_t table[256];
    static bool initialized = false;
    if (!initialized) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            }
            table[i] = c;
        }
        initialized = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        c = table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}

uint32_t png_adler32(const uint8_t* data, size_t len) {
    constexpr uint32_t MOD_ADLER = 65521u;
    uint32_t s1 = 1u;
    uint32_t s2 = 0u;
    for (size_t i = 0; i < len; ++i) {
        s1 = (s1 + data[i]) % MOD_ADLER;
        s2 = (s2 + s1) % MOD_ADLER;
    }
    return (s2 << 16) | s1;
}

void push_be32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >>  8) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >>  0) & 0xFFu));
}

void push_le16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>((v >> 0) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
}

void append_png_chunk(std::vector<uint8_t>& out,
                      const char type[4],
                      const uint8_t* payload,
                      size_t payload_len) {
    push_be32(out, static_cast<uint32_t>(payload_len));
    size_t type_offset = out.size();
    out.insert(out.end(), reinterpret_cast<const uint8_t*>(type),
               reinterpret_cast<const uint8_t*>(type) + 4);
    if (payload_len > 0 && payload != nullptr) {
        out.insert(out.end(), payload, payload + payload_len);
    }
    uint32_t crc = png_crc32(out.data() + type_offset, 4 + payload_len);
    push_be32(out, crc);
}

bool write_rgba_png(const fs::path& path,
                    uint32_t width,
                    uint32_t height,
                    const uint8_t* top_down_rgba) {
    const size_t row_bytes = static_cast<size_t>(width) * 4;
    const size_t raw_len   = static_cast<size_t>(height) * (1 + row_bytes);

    std::vector<uint8_t> raw_stream;
    raw_stream.reserve(raw_len);
    for (uint32_t y = 0; y < height; ++y) {
        raw_stream.push_back(0x00); // Filter type 0 (None)
        const uint8_t* row = top_down_rgba + static_cast<size_t>(y) * row_bytes;
        raw_stream.insert(raw_stream.end(), row, row + row_bytes);
    }

    std::vector<uint8_t> zlib_stream;
    zlib_stream.reserve(raw_len + (raw_len / 65535 + 2) * 5 + 8);
    zlib_stream.push_back(0x78); // CMF: DEFLATE, 32K window
    zlib_stream.push_back(0x01); // FLG: Fastest / no preset dict

    size_t offset = 0;
    while (offset < raw_stream.size()) {
        size_t remaining = raw_stream.size() - offset;
        uint16_t block_len = static_cast<uint16_t>(std::min<size_t>(65535, remaining));
        bool is_final = (offset + block_len == raw_stream.size());

        zlib_stream.push_back(is_final ? 0x01 : 0x00);
        push_le16(zlib_stream, block_len);
        push_le16(zlib_stream, static_cast<uint16_t>(~block_len));
        zlib_stream.insert(zlib_stream.end(),
                           raw_stream.begin() + static_cast<std::ptrdiff_t>(offset),
                           raw_stream.begin() + static_cast<std::ptrdiff_t>(offset + block_len));
        offset += block_len;
    }
    push_be32(zlib_stream, png_adler32(raw_stream.data(), raw_stream.size()));

    std::vector<uint8_t> png;
    png.reserve(zlib_stream.size() + 64);
    const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    png.insert(png.end(), sig, sig + 8);

    std::vector<uint8_t> ihdr;
    ihdr.reserve(13);
    push_be32(ihdr, width);
    push_be32(ihdr, height);
    ihdr.push_back(8); // Bit depth
    ihdr.push_back(6); // Color type: RGBA
    ihdr.push_back(0); // Compression method
    ihdr.push_back(0); // Filter method
    ihdr.push_back(0); // Interlace method
    append_png_chunk(png, "IHDR", ihdr.data(), ihdr.size());
    append_png_chunk(png, "IDAT", zlib_stream.data(), zlib_stream.size());
    append_png_chunk(png, "IEND", nullptr, 0);

    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(png.data()),
              static_cast<std::streamsize>(png.size()));
    return out.good();
}

// -----------------------------------------------------------------------------
// Helpers
// -----------------------------------------------------------------------------
std::string read_text_file(const fs::path& path) {
    std::ifstream f(path);
    if (!f) return {};
    return std::string((std::istreambuf_iterator<char>(f)),
                        std::istreambuf_iterator<char>());
}

void upload_default_slot1_badge(masl_gl_renderer_t* gl) {
    constexpr uint32_t W = 64, H = 64;
    std::vector<uint8_t> rgba(W * H * 4);
    for (uint32_t y = 0; y < H; ++y) {
        for (uint32_t x = 0; x < W; ++x) {
            bool checker = ((x / 8) ^ (y / 8)) & 1;
            size_t i = (y * W + x) * 4;
            rgba[i + 0] = checker ? 226 : 36;
            rgba[i + 1] = checker ? 74  : 42;
            rgba[i + 2] = checker ? 51  : 54;
            rgba[i + 3] = 255;
        }
    }
    masl_gl_upload_image_rgba(gl, 1, W, H, rgba.data());
}

enum class ExportMode {
    PngSequence,
    FfmpegMp4,
    RawStdout
};

struct ExportOptions {
    fs::path   script_path;
    ExportMode mode         = ExportMode::PngSequence;
    fs::path   png_dir      = "out_frames";
    fs::path   mp4_path     = "output.mp4";
    std::string ffmpeg_bin  = "ffmpeg";
    uint32_t   width        = 0; // 0 = use script canvas width
    uint32_t   height       = 0; // 0 = use script canvas height
    float      fps          = 0.0f; // 0 = use script fps
    float      start_sec    = 0.0f;
    float      duration_sec = -1.0f; // negative = full script duration
};

void print_usage(const char* argv0) {
    std::fprintf(stderr,
        "Usage: %s <script.masl> [options]\n\n"
        "Output Modes:\n"
        "  --png-dir <dir>       Render PNG frame sequence (default: ./out_frames)\n"
        "  --mp4 <file.mp4>      Pipe raw RGBA frames directly to FFmpeg (H.264 yuv420p)\n"
        "  --raw-stdout          Write raw top-down RGBA8 frames to stdout\n\n"
        "Render Options:\n"
        "  --width <px>          Override output width\n"
        "  --height <px>         Override output height\n"
        "  --fps <rate>          Override framerate\n"
        "  --start <sec>         Start timestamp in seconds (default: 0.0)\n"
        "  --duration <sec>      Duration to render in seconds (default: full timeline)\n"
        "  --ffmpeg-bin <path>   Path to ffmpeg executable (default: ffmpeg)\n",
        argv0);
}

bool parse_args(int argc, char** argv, ExportOptions& opts) {
    if (argc < 2) {
        print_usage(argv[0]);
        return false;
    }
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage(argv[0]);
            return false;
        } else if (arg == "--png-dir" && i + 1 < argc) {
            opts.mode = ExportMode::PngSequence;
            opts.png_dir = argv[++i];
        } else if (arg == "--mp4" && i + 1 < argc) {
            opts.mode = ExportMode::FfmpegMp4;
            opts.mp4_path = argv[++i];
        } else if (arg == "--raw-stdout") {
            opts.mode = ExportMode::RawStdout;
        } else if (arg == "--width" && i + 1 < argc) {
            opts.width = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        } else if (arg == "--height" && i + 1 < argc) {
            opts.height = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        } else if (arg == "--fps" && i + 1 < argc) {
            opts.fps = std::strtof(argv[++i], nullptr);
        } else if (arg == "--start" && i + 1 < argc) {
            opts.start_sec = std::strtof(argv[++i], nullptr);
        } else if (arg == "--duration" && i + 1 < argc) {
            opts.duration_sec = std::strtof(argv[++i], nullptr);
        } else if (arg == "--ffmpeg-bin" && i + 1 < argc) {
            opts.ffmpeg_bin = argv[++i];
        } else if (!arg.empty() && arg[0] != '-') {
            opts.script_path = arg;
        } else {
            std::fprintf(stderr, "Unknown or incomplete argument: %s\n", arg.c_str());
            print_usage(argv[0]);
            return false;
        }
    }
    return !opts.script_path.empty();
}

} // namespace

int main(int argc, char** argv) {
    ExportOptions opts;
    if (!parse_args(argc, argv, opts)) {
        return 1;
    }

    std::string src = read_text_file(opts.script_path);
    if (src.empty()) {
        std::fprintf(stderr, "[masl_export] Failed to read script: %s\n",
                     opts.script_path.string().c_str());
        return 1;
    }

    masl_engine_t* engine = masl_create(8 * 1024 * 1024);
    std::string script_path_str = opts.script_path.string();
    if (!masl_compile_with_path(engine, src.data(), src.size(), script_path_str.c_str())) {
        std::fprintf(stderr, "[masl_export] Compile error: %s\n", masl_get_error(engine));
        masl_destroy(engine);
        return 1;
    }

    masl_info_t info = masl_get_info(engine);
    const uint32_t out_w   = (opts.width > 0)  ? opts.width  : info.width;
    const uint32_t out_h   = (opts.height > 0) ? opts.height : info.height;
    const float    out_fps = (opts.fps > 0.0f) ? opts.fps    : info.fps;
    const float    total_d = (opts.duration_sec >= 0.0f)
                                 ? opts.duration_sec
                                 : std::max(0.0f, info.total_duration_sec - opts.start_sec);

    if (out_w == 0 || out_h == 0 || out_fps <= 0.0f) {
        std::fprintf(stderr, "[masl_export] Invalid output dimensions or FPS.\n");
        masl_destroy(engine);
        return 1;
    }

    const uint32_t frame_count = std::max<uint32_t>(
        1u, static_cast<uint32_t>(std::ceil(total_d * out_fps - 1e-6f)));

    // Initialize hidden OpenGL 3.3 Core context
    if (!glfwInit()) {
        std::fprintf(stderr, "[masl_export] Failed to initialize GLFW.\n");
        masl_destroy(engine);
        return 1;
    }
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#if defined(__APPLE__)
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif

    GLFWwindow* hidden_win = glfwCreateWindow(16, 16, "masl_export_offscreen", nullptr, nullptr);
    if (!hidden_win) {
        std::fprintf(stderr, "[masl_export] Failed to create offscreen OpenGL 3.3 context.\n");
        glfwTerminate();
        masl_destroy(engine);
        return 1;
    }
    glfwMakeContextCurrent(hidden_win);

    masl_gl_renderer_t* gl = masl_gl_create(out_w, out_h);
    upload_default_slot1_badge(gl);
    masl_gl_sync_assets(gl, engine);

    FILE* pipe_out = nullptr;
    if (opts.mode == ExportMode::PngSequence) {
        std::error_code ec;
        fs::create_directories(opts.png_dir, ec);
    } else if (opts.mode == ExportMode::FfmpegMp4) {
        const char* audio_path_c = masl_get_audio_path(engine);
        const std::string audio_path = audio_path_c ? audio_path_c : "";
        const float audio_seek = opts.start_sec + masl_get_audio_offset(engine);

        std::ostringstream cmd_ss;
        cmd_ss << "\"" << opts.ffmpeg_bin << "\" -y -loglevel error "
               << "-f rawvideo -pixel_format rgba "
               << "-video_size " << out_w << "x" << out_h << " "
               << "-framerate " << out_fps << " -i - ";

        if (!audio_path.empty()) {
            if (audio_seek > 1e-4f) {
                cmd_ss << "-ss " << audio_seek << " ";
            } else if (audio_seek < -1e-4f) {
                cmd_ss << "-itsoffset " << (-audio_seek) << " ";
            }
            cmd_ss << "-i \"" << audio_path << "\" ";
        }

        cmd_ss << "-c:v libx264 -pix_fmt yuv420p -crf 18 ";
        if (!audio_path.empty()) {
            cmd_ss << "-c:a aac -shortest ";
        }
        cmd_ss << "\"" << opts.mp4_path.string() << "\"";

        const std::string cmd = cmd_ss.str();
#if defined(_WIN32)
        pipe_out = _popen(cmd.c_str(), "wb");
#else
        pipe_out = popen(cmd.c_str(), "w");
#endif
        if (!pipe_out) {
            std::fprintf(stderr, "[masl_export] Failed to launch FFmpeg: %s\n", cmd.c_str());
            masl_gl_destroy(gl);
            glfwDestroyWindow(hidden_win);
            glfwTerminate();
            masl_destroy(engine);
            return 1;
        }
    } else if (opts.mode == ExportMode::RawStdout) {
#if defined(_WIN32)
        _setmode(_fileno(stdout), _O_BINARY);
#endif
        pipe_out = stdout;
    }

    std::fprintf(stderr, "[masl_export] Rendering %u frames (%ux%u @ %.2f fps)...\n",
                 frame_count, out_w, out_h, out_fps);

    const size_t row_bytes   = static_cast<size_t>(out_w) * 4;
    const size_t frame_bytes = row_bytes * static_cast<size_t>(out_h);
    std::vector<uint8_t> gl_bottom_up(frame_bytes);
    std::vector<uint8_t> top_down(frame_bytes);

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    const GLuint out_tex = static_cast<GLuint>(masl_gl_get_output_texture(gl));

    bool ok = true;
    for (uint32_t f = 0; f < frame_count; ++f) {
        const float t = opts.start_sec + static_cast<float>(f) / out_fps;
        const void* packet = masl_eval_frame(engine, t);
        if (!packet) {
            std::fprintf(stderr, "\n[masl_export] VM eval error at frame %u (t=%.3fs): %s\n",
                         f, t, masl_get_error(engine));
            ok = false;
            break;
        }

        masl_gl_render(gl, packet);
        glFinish();

        glBindTexture(GL_TEXTURE_2D, out_tex);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, gl_bottom_up.data());

        // Flip OpenGL bottom-up scanlines to standard top-down raster order
        for (uint32_t y = 0; y < out_h; ++y) {
            const uint8_t* src_row = gl_bottom_up.data() + static_cast<size_t>(out_h - 1 - y) * row_bytes;
            uint8_t*       dst_row = top_down.data() + static_cast<size_t>(y) * row_bytes;
            std::memcpy(dst_row, src_row, row_bytes);
        }

        if (opts.mode == ExportMode::PngSequence) {
            char filename[64];
            std::snprintf(filename, sizeof(filename), "frame_%06u.png", f);
            fs::path out_file = opts.png_dir / filename;
            if (!write_rgba_png(out_file, out_w, out_h, top_down.data())) {
                std::fprintf(stderr, "\n[masl_export] Failed writing %s\n",
                             out_file.string().c_str());
                ok = false;
                break;
            }
        } else {
            size_t written = std::fwrite(top_down.data(), 1, frame_bytes, pipe_out);
            if (written != frame_bytes) {
                std::fprintf(stderr, "\n[masl_export] Pipe write failed at frame %u\n", f);
                ok = false;
                break;
            }
        }

        if (opts.mode != ExportMode::RawStdout && ((f + 1) % 30 == 0 || f + 1 == frame_count)) {
            std::fprintf(stderr, "\r[masl_export] Frame %u / %u (%.1f%%)",
                         f + 1, frame_count,
                         100.0 * double(f + 1) / double(frame_count));
            std::fflush(stderr);
        }
    }

    if (opts.mode != ExportMode::RawStdout) {
        std::fprintf(stderr, "\n");
    }

    if (opts.mode == ExportMode::FfmpegMp4 && pipe_out) {
#if defined(_WIN32)
        int rc = _pclose(pipe_out);
#else
        int rc = pclose(pipe_out);
#endif
        if (rc != 0) {
            std::fprintf(stderr, "[masl_export] FFmpeg exited with status %d\n", rc);
            ok = false;
        }
    } else if (opts.mode == ExportMode::RawStdout && pipe_out) {
        std::fflush(pipe_out);
    }

    masl_gl_destroy(gl);
    glfwDestroyWindow(hidden_win);
    glfwTerminate();
    masl_destroy(engine);

    if (ok) {
        if (opts.mode == ExportMode::PngSequence) {
            std::fprintf(stderr, "[masl_export] Done -> %s/frame_000000.png .. frame_%06u.png\n",
                         opts.png_dir.string().c_str(), frame_count - 1);
        } else if (opts.mode == ExportMode::FfmpegMp4) {
            std::fprintf(stderr, "[masl_export] Done -> %s\n", opts.mp4_path.string().c_str());
        }
    }
    return ok ? 0 : 1;
}
