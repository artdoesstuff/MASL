#include "masl.h"
#include "ir/masl_ir.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

static std::string read_file(const char* p) {
    std::ifstream f(p);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

int main() {
    masl_engine_t* eng = masl_create(4 * 1024 * 1024);
    assert(eng != nullptr);

    // 1. Test trim/dash + cumulative PathSeg arc length
    {
        std::string src = read_file("tests/scripts/01_trim_dash.masl");
        assert(!src.empty());
        assert(masl_compile_with_path(eng, src.data(), src.size(), "tests/scripts/01_trim_dash.masl"));
        const auto* pkt = static_cast<const masl::FramePacket*>(masl_eval_frame(eng, 0.4f));
        assert(pkt != nullptr);
        assert(pkt->command_count >= 3);
        assert(pkt->path_seg_count >= 2);
        // Cumulative arc length on the bezier must be strictly positive and monotonic
        assert(pkt->path_segments[pkt->path_seg_count - 1].pad > 10.0f);
    }

    // 2. Test gradients & clip blocks
    {
        std::string src = read_file("tests/scripts/02_grad_clip.masl");
        assert(masl_compile_with_path(eng, src.data(), src.size(), "tests/scripts/02_grad_clip.masl"));
        const auto* pkt = static_cast<const masl::FramePacket*>(masl_eval_frame(eng, 0.2f));
        assert(pkt != nullptr);
        bool saw_begin = false, saw_end_shape = false, saw_end = false;
        for (uint32_t i = 0; i < pkt->command_count; ++i) {
            auto t = static_cast<masl::PrimType>(pkt->commands[i].type);
            if (t == masl::PrimType::BeginClip)    saw_begin = true;
            if (t == masl::PrimType::EndClipShape) saw_end_shape = true;
            if (t == masl::PrimType::EndClip)      saw_end = true;
        }
        assert(saw_begin && saw_end_shape && saw_end);
    }

    // 3. Test deterministic noise(x, y, z) and rand(seed) across forward/backward scrub
    {
        std::string src = read_file("tests/scripts/03_noise_rand.masl");
        assert(masl_compile_with_path(eng, src.data(), src.size(), "tests/scripts/03_noise_rand.masl"));
        const auto* pkt_a = static_cast<const masl::FramePacket*>(masl_eval_frame(eng, 0.3f));
        assert(pkt_a && pkt_a->command_count == 40);
        masl::DrawCmd first_snap = pkt_a->commands[0];

        // Scrub elsewhere then scrub back to 0.3f
        assert(masl_eval_frame(eng, 0.1f) != nullptr);
        const auto* pkt_b = static_cast<const masl::FramePacket*>(masl_eval_frame(eng, 0.3f));
        assert(pkt_b && pkt_b->command_count == 40);
        assert(std::memcmp(&first_snap, &pkt_b->commands[0], sizeof(masl::DrawCmd)) == 0);
    }

    // 4. Test CSV/JSON loading + --var overrides
    {
        std::string src = read_file("tests/scripts/04_data_vars.masl");
        masl_set_var(eng, "title", "Q4");
        assert(masl_compile_with_path(eng, src.data(), src.size(), "tests/scripts/04_data_vars.masl"));
        const auto* pkt_q4 = static_cast<const masl::FramePacket*>(masl_eval_frame(eng, 0.2f));
        assert(pkt_q4 != nullptr);
        uint32_t cmds_q4 = pkt_q4->command_count;
        // 4 csv bars + 4 json bars + glyphs for "Report: Q4"
        assert(cmds_q4 >= 16);
        assert(masl_get_import_count(eng) >= 2);
    }

    // 5. Test cached layer metadata
    {
        std::string src = read_file("tests/scripts/05_cache_layer.masl");
        assert(masl_compile_with_path(eng, src.data(), src.size(), "tests/scripts/05_cache_layer.masl"));
        const auto* pkt = static_cast<const masl::FramePacket*>(masl_eval_frame(eng, 0.25f));
        assert(pkt && pkt->layer_count == 2);
        assert(pkt->layers[0].cache_static && pkt->layers[1].cache_static);
        assert(pkt->layers[0].cache_key != pkt->layers[1].cache_key);
        assert(std::fabs(pkt->layers[1].offset_x - 10.0f) < 1e-4f);
    }

    masl_destroy(eng);
    std::printf("[masl_vm_tests] All 5 VM/compiler regression tests passed.\n");
    return 0;
}
