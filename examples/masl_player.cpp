#include "masl.h"
#include "miniaudio.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

struct PlayerAudio {
    ma_engine engine{};
    bool      engine_ok    = false;
    ma_sound  sound{};
    bool      sound_loaded = false;
    uint32_t  sample_rate  = 44100;
    float     length_sec   = 0.0f;
    float     offset_sec   = 0.0f;

    bool init() {
        ma_result r = ma_engine_init(nullptr, &engine);
        engine_ok = (r == MA_SUCCESS);
        if (!engine_ok) {
            std::fprintf(stderr, "[MASL] Audio device unavailable (err %d); continuing muted\n", int(r));
        }
        return engine_ok;
    }

    void unload() {
        if (sound_loaded) {
            ma_sound_stop(&sound);
            ma_sound_uninit(&sound);
            sound_loaded = false;
        }
        length_sec = 0.0f;
    }

    void load_from_engine(const masl_engine_t* masl_eng, double current_playhead) {
        if (!engine_ok) return;
        const char* p = masl_get_audio_path(masl_eng);
        offset_sec = masl_get_audio_offset(masl_eng);
        std::string audio_path = p ? p : "";

        unload();
        if (audio_path.empty()) return;

        ma_result r = ma_sound_init_from_file(
            &engine, audio_path.c_str(),
            MA_SOUND_FLAG_STREAM | MA_SOUND_FLAG_NO_SPATIALIZATION,
            nullptr, nullptr, &sound);
        if (r != MA_SUCCESS) {
            std::fprintf(stderr, "[MASL] Failed to load audio '%s' (err %d)\n",
                         audio_path.c_str(), int(r));
            return;
        }
        sound_loaded = true;

        ma_format fmt = ma_format_unknown;
        ma_uint32 ch  = 0, sr = 44100;
        if (ma_sound_get_data_format(&sound, &fmt, &ch, &sr, nullptr, 0) == MA_SUCCESS && sr > 0) {
            sample_rate = sr;
        }
        ma_sound_get_length_in_seconds(&sound, &length_sec);

        const double target = current_playhead + double(offset_sec);
        if (target >= 0.0 && (length_sec <= 0.0f || target < double(length_sec))) {
            ma_sound_seek_to_pcm_frame(&sound, static_cast<ma_uint64>(target * double(sample_rate)));
        }
    }

    void sync(double playhead, bool paused) {
        if (!engine_ok || !sound_loaded) return;

        const double target   = playhead + double(offset_sec);
        const bool   in_range = (target >= 0.0) && (length_sec <= 0.0f || target < double(length_sec));

        if (paused || !in_range) {
            if (ma_sound_is_playing(&sound)) {
                ma_sound_stop(&sound);
            }
            ma_sound_set_volume(&sound, 0.0f);
            return;
        }

        ma_sound_set_volume(&sound, 1.0f);
        float cur_sec = 0.0f;
        ma_sound_get_cursor_in_seconds(&sound, &cur_sec);
        if (std::fabs(double(cur_sec) - target) > 0.065) {
            ma_sound_seek_to_pcm_frame(&sound, static_cast<ma_uint64>(target * double(sample_rate)));
        }
        if (!ma_sound_is_playing(&sound)) {
            ma_sound_start(&sound);
        }
    }

    void destroy() {
        unload();
        if (engine_ok) {
            ma_engine_uninit(&engine);
            engine_ok = false;
        }
    }
};

static std::string read_text_file(const fs::path& path) {
    std::ifstream f(path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static bool reload_script(masl_engine_t* engine,
                          masl_gl_renderer_t* gl,
                          PlayerAudio* audio,
                          double playhead,
                          const fs::path& script_path) {
    std::string src = read_text_file(script_path);
    std::string path_str = script_path.string();
    if (!masl_compile_with_path(engine, src.data(), src.size(), path_str.c_str())) {
        std::fprintf(stderr, "[MASL] Compile error: %s\n", masl_get_error(engine));
        return false;
    }
    if (gl != nullptr) {
        masl_gl_sync_assets(gl, engine);
    }
    if (audio != nullptr) {
        audio->load_from_engine(engine, playhead);
    }
    masl_info_t info = masl_get_info(engine);
    std::printf("[MASL] Loaded %s (%ux%u @ %.0ffps, %.2fs, %u shots)\n",
                path_str.c_str(),
                info.width, info.height, info.fps,
                info.total_duration_sec, info.shot_count);
    return true;
}

static void upload_default_slot1_badge(masl_gl_renderer_t* gl) {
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

struct PlayerState {
    bool   paused   = false;
    double playhead = 0.0;
    double duration = 1.0;
};

static void key_callback(GLFWwindow* win, int key, int /*scancode*/, int action, int /*mods*/) {
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return;
    auto* state = static_cast<PlayerState*>(glfwGetWindowUserPointer(win));
    if (!state) return;

    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS) {
        state->paused = !state->paused;
    } else if (key == GLFW_KEY_RIGHT) {
        state->playhead = std::min(state->duration, state->playhead + 0.1);
    } else if (key == GLFW_KEY_LEFT) {
        state->playhead = std::max(0.0, state->playhead - 0.1);
    } else if (key == GLFW_KEY_R && action == GLFW_PRESS) {
        state->playhead = 0.0;
    }
}

int main(int argc, char** argv) {
    fs::path script_path = (argc > 1) ? argv[1] : "examples/showcase.masl";

    masl_engine_t* engine = masl_create(4 * 1024 * 1024);
    if (!reload_script(engine, nullptr, nullptr, 0.0, script_path)) {
        masl_destroy(engine);
        return 1;
    }
    masl_info_t info = masl_get_info(engine);

    if (!glfwInit()) {
        masl_destroy(engine);
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#if defined(__APPLE__)
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif

    GLFWwindow* win = glfwCreateWindow(int(info.width), int(info.height), "Melovio Player", nullptr, nullptr);
    if (!win) {
        glfwTerminate();
        masl_destroy(engine);
        return 1;
    }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);

    PlayerState state{};
    state.duration = info.total_duration_sec;
    glfwSetWindowUserPointer(win, &state);
    glfwSetKeyCallback(win, key_callback);

    masl_gl_renderer_t* gl = masl_gl_create(info.width, info.height);
    upload_default_slot1_badge(gl);
    masl_gl_sync_assets(gl, engine);

    PlayerAudio audio{};
    audio.init();
    audio.load_from_engine(engine, state.playhead);

    std::error_code ec;
    auto last_write = fs::last_write_time(script_path, ec);
    double prev_wall = glfwGetTime();

    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();

        double now = glfwGetTime();
        double dt  = now - prev_wall;
        prev_wall  = now;

        auto cur_write = fs::last_write_time(script_path, ec);
        if (!ec && cur_write != last_write) {
            last_write = cur_write;
            if (reload_script(engine, gl, &audio, state.playhead, script_path)) {
                info = masl_get_info(engine);
                state.duration = info.total_duration_sec;
                masl_gl_resize(gl, info.width, info.height);
            }
        }

        if (!state.paused) {
            state.playhead += dt;
            if (info.total_duration_sec > 0.0f && state.playhead > info.total_duration_sec) {
                state.playhead = 0.0;
            }
        }

        audio.sync(state.playhead, state.paused);

        const void* packet = masl_eval_frame(engine, static_cast<float>(state.playhead));
        if (packet) {
            masl_gl_render(gl, packet);
            int fb_w = 0, fb_h = 0;
            glfwGetFramebufferSize(win, &fb_w, &fb_h);
            masl_gl_blit_to_screen(gl, uint32_t(fb_w), uint32_t(fb_h));
        }

        glfwSwapBuffers(win);
    }

    audio.destroy();
    masl_gl_destroy(gl);
    masl_destroy(engine);
    glfwTerminate();
    return 0;
}
