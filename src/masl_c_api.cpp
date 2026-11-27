#include "masl.h"
#include "backends/gl/masl_gl.hpp"
#include "compiler/compiler.hpp"
#include "font/masl_font.hpp"
#include "ir/masl_ir.hpp"
#include "vm/vm.hpp"
#include <string>
#include <vector>

struct masl_engine {
    std::vector<uint8_t>  arena_storage;
    masl::FrameArena      arena;
    masl::FontAtlas       font_atlas;
    masl::CompiledProgram program;
    masl::FramePacket     packet{};
    std::string           last_error;

    explicit masl_engine(size_t arena_bytes)
        : arena_storage(arena_bytes > 0 ? arena_bytes : (4 * 1024 * 1024)),
          arena(arena_storage.data(), arena_storage.size()) {
        masl::build_default_font_atlas(font_atlas);
    }
};

extern "C" {

masl_engine_t* masl_create(size_t frame_arena_bytes) {
    return new masl_engine(frame_arena_bytes);
}

void masl_destroy(masl_engine_t* engine) {
    delete engine;
}

bool masl_compile(masl_engine_t* engine, const char* source, size_t length) {
    return masl_compile_with_path(engine, source, length, nullptr);
}

bool masl_compile_with_path(masl_engine_t* engine,
                            const char* source,
                            size_t length,
                            const char* file_path) {
    if (!engine || !source) return false;
    engine->last_error.clear();
    return masl::compile_masl(std::string_view(source, length),
                              engine->program,
                              engine->last_error,
                              file_path ? std::string_view(file_path) : std::string_view{});
}

const char* masl_get_error(const masl_engine_t* engine) {
    if (!engine) return "Null engine";
    return engine->last_error.c_str();
}

masl_info_t masl_get_info(const masl_engine_t* engine) {
    masl_info_t info{};
    if (!engine) return info;
    info.width              = engine->program.width;
    info.height             = engine->program.height;
    info.fps                = engine->program.fps;
    info.total_duration_sec = engine->program.total_duration();
    info.shot_count         = static_cast<uint32_t>(engine->program.shots.size());
    info.asset_count        = static_cast<uint32_t>(engine->program.assets.size());
    return info;
}

uint32_t masl_get_import_count(const masl_engine_t* engine) {
    if (!engine) return 0;
    return static_cast<uint32_t>(engine->program.imported_files.size());
}

const char* masl_get_import_path(const masl_engine_t* engine, uint32_t index) {
    if (!engine || index >= engine->program.imported_files.size()) return "";
    return engine->program.imported_files[index].c_str();
}

const char* masl_get_audio_path(const masl_engine_t* engine) {
    if (!engine) return "";
    return engine->program.audio.file_path.c_str();
}

float masl_get_audio_offset(const masl_engine_t* engine) {
    if (!engine) return 0.0f;
    return engine->program.audio.offset_sec;
}

const void* masl_eval_frame(masl_engine_t* engine, float time_sec) {
    if (!engine) return nullptr;
    engine->last_error.clear();
    if (!masl::VirtualMachine::eval(engine->program,
                                    engine->font_atlas,
                                    time_sec,
                                    engine->arena,
                                    engine->packet,
                                    engine->last_error)) {
        return nullptr;
    }
    return &engine->packet;
}

const char* masl_get_active_caption(const masl_engine_t* engine) {
    if (!engine || !engine->packet.active_caption) return "";
    return engine->packet.active_caption;
}

masl_gl_renderer_t* masl_gl_create(uint32_t width, uint32_t height) {
    return reinterpret_cast<masl_gl_renderer_t*>(new masl::OpenGLRenderer(width, height));
}

void masl_gl_resize(masl_gl_renderer_t* gl, uint32_t width, uint32_t height) {
    if (!gl) return;
    reinterpret_cast<masl::OpenGLRenderer*>(gl)->resize(width, height);
}

bool masl_gl_upload_image_rgba(masl_gl_renderer_t* gl,
                               uint32_t asset_id,
                               uint32_t width,
                               uint32_t height,
                               const uint8_t* rgba_pixels) {
    if (!gl) return false;
    return reinterpret_cast<masl::OpenGLRenderer*>(gl)->upload_image_rgba(
        asset_id, width, height, rgba_pixels);
}

bool masl_gl_load_image_file(masl_gl_renderer_t* gl,
                             uint32_t asset_id,
                             const char* file_path) {
    if (!gl) return false;
    return reinterpret_cast<masl::OpenGLRenderer*>(gl)->load_image_file(asset_id, file_path);
}

void masl_gl_sync_assets(masl_gl_renderer_t* gl, const masl_engine_t* engine) {
    if (!gl || !engine) return;
    auto* renderer = reinterpret_cast<masl::OpenGLRenderer*>(gl);
    for (const auto& asset : engine->program.assets) {
        if (!asset.file_path.empty()) {
            renderer->load_image_file(asset.slot_id, asset.file_path.c_str());
        }
    }
}

void masl_gl_render(masl_gl_renderer_t* gl, const void* frame_packet) {
    if (!gl || !frame_packet) return;
    reinterpret_cast<masl::OpenGLRenderer*>(gl)->render(
        *reinterpret_cast<const masl::FramePacket*>(frame_packet));
}

void masl_gl_blit_to_screen(masl_gl_renderer_t* gl, uint32_t window_w, uint32_t window_h) {
    if (!gl) return;
    reinterpret_cast<masl::OpenGLRenderer*>(gl)->blit_to_screen(window_w, window_h);
}

uint32_t masl_gl_get_output_texture(const masl_gl_renderer_t* gl) {
    if (!gl) return 0;
    return reinterpret_cast<const masl::OpenGLRenderer*>(gl)->output_texture();
}

void masl_gl_destroy(masl_gl_renderer_t* gl) {
    delete reinterpret_cast<masl::OpenGLRenderer*>(gl);
}

} // extern "C"
