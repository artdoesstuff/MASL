#pragma once

#include "../../ir/masl_ir.hpp"
#include <cstdint>

namespace masl {

class OpenGLRenderer {
public:
    static constexpr uint32_t MAX_ASSETS = 256;

    OpenGLRenderer(uint32_t width, uint32_t height);
    ~OpenGLRenderer();

    OpenGLRenderer(const OpenGLRenderer&) = delete;
    OpenGLRenderer& operator=(const OpenGLRenderer&) = delete;

    void resize(uint32_t width, uint32_t height);
    bool upload_image_rgba(uint32_t asset_id, uint32_t width, uint32_t height, const uint8_t* rgba);
    bool load_image_file(uint32_t asset_id, const char* file_path);

    void render(const FramePacket& packet);
    void blit_to_screen(uint32_t window_w, uint32_t window_h);
    uint32_t output_texture() const noexcept { return scene_tex_; }

private:
    uint32_t width_  = 0;
    uint32_t height_ = 0;

    uint32_t empty_vao_   = 0;
    uint32_t cmd_tbo_buf_ = 0;
    uint32_t cmd_tbo_tex_ = 0;
    uint32_t seg_tbo_buf_ = 0;
    uint32_t seg_tbo_tex_ = 0;
    uint32_t font_tex_    = 0;
    uint32_t fallback_tex_ = 0;
    uint32_t asset_textures_[MAX_ASSETS]{};

    uint32_t sdf_prog_    = 0;
    uint32_t blend_prog_  = 0;
    uint32_t post_prog_   = 0;

    uint32_t layer_fbo_   = 0, layer_tex_ = 0;
    uint32_t scene_fbo_   = 0, scene_tex_ = 0;
    uint32_t ping_fbo_    = 0, ping_tex_  = 0;

    void create_font_atlas();
    void rebuild_targets();
    void destroy_targets();
};

} // namespace masl