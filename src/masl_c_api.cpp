#include "../include/masl.h"
#include "backends/gl/masl_gl.hpp"
#include "compiler/compiler.hpp"
#include "vm/vm.hpp"
#include <vector>

struct masl_engine {
    std::vector<uint8_t>  arena_storage;
    masl::FrameArena      arena;
    masl::CompiledProgram program;
    masl::VirtualMachine  vm;
    masl::FramePacket     last_packet{};
    std::string           last_error;

    explicit masl_engine(size_t arena_bytes)
        : arena_storage(arena_bytes),
          arena(arena_storage.data(), arena_storage.size()) {}
};

extern "C" {

masl_engine_t* masl_create(size_t frame_arena_bytes) {
    return new masl_engine(frame_arena_bytes ? frame_arena_bytes : (2 * 1024 * 1024));
}

void masl_destroy(masl_engine_t* engine) {
    delete engine;
}

bool masl_compile(masl_engine_t* engine, const char* source, size_t length) {
    if (!engine || !source) return false;
    engine->last_error.clear();
    return masl::compile_masl(std::string_view(source, length),
                              engine->program,
                              engine->last_error);
}

const char* masl_get_error(const masl_engine_t* engine) {
    return engine ? engine->last_error.c_str() : "";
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

const void* masl_eval_frame(masl_engine_t* engine, float time_sec) {
    if (!engine) return nullptr;
    if (!engine->vm.eval(engine->program, time_sec, engine->arena,
                         engine->last_packet, engine->last_error)) {
        return nullptr;
    }
    return &engine->last_packet;
}

const char* masl_get_active_caption(const masl_engine_t* engine) {
    return (engine && engine->last_packet.active_caption)
               ? engine->last_packet.active_caption
               : "";
}

masl_gl_renderer_t* masl_gl_create(uint32_t width, uint32_t height) {
    return reinterpret_cast<masl_gl_renderer_t*>(new masl::OpenGLRenderer(width, height));
}

void masl_gl_resize(masl_gl_renderer_t* gl, uint32_t width, uint32_t height) {
    if (gl) reinterpret_cast<masl::OpenGLRenderer*>(gl)->resize(width, height);
}

void masl_gl_render(masl_gl_renderer_t* gl, const void* frame_packet) {
    if (gl && frame_packet) {
        reinterpret_cast<masl::OpenGLRenderer*>(gl)->render(
            *static_cast<const masl::FramePacket*>(frame_packet));
    }
}

uint32_t masl_gl_get_output_texture(const masl_gl_renderer_t* gl) {
    return gl ? reinterpret_cast<const masl::OpenGLRenderer*>(gl)->output_texture() : 0;
}

void masl_gl_destroy(masl_gl_renderer_t* gl) {
    delete reinterpret_cast<masl::OpenGLRenderer*>(gl);
}

void masl_gl_blit_to_screen(masl_gl_renderer_t* gl, uint32_t window_w, uint32_t window_h) {
    if (gl) reinterpret_cast<masl::OpenGLRenderer*>(gl)->blit_to_screen(window_w, window_h);
}

} // extern "C"