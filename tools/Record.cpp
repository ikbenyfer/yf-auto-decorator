// Records what the game draws to a video, at a steady 30 frames a second of game time. Developer tool, not in release builds.
// YFAD_RECORD=<file.mp4> records from the first level that is played, for YFAD_RECORD_FRAMES frames (default 900).
#include <Geode/Geode.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/CCEGLView.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <cstdio>

using namespace geode::prelude;

namespace {
    std::FILE* g_file = nullptr;
    int g_frames = 0, g_left = 0, g_w = 0, g_h = 0;
    bool g_odd = false;
    std::vector<unsigned char> g_px, g_half;
    std::string g_name;
}

/// Frames go to <file>.raw at half the size, rgb24, bottom row first; <file>.txt has the size. ffmpeg makes the video afterwards.
void devRecordStop() {
    if (!g_file) return;
    std::fclose(g_file);
    g_file = nullptr;
    std::FILE* info = std::fopen((g_name + ".txt").c_str(), "w");
    if (info) std::fprintf(info, "%d %d %d\n", g_w / 2, g_h / 2, g_frames), std::fclose(info);
    log::info("recording stopped after {} frames", g_frames);
}

void devRecordStart(std::string const& file, int frames) {
    devRecordStop();
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    g_w = vp[2] & ~3, g_h = vp[3] & ~3, g_frames = 0, g_left = frames, g_name = file;
    g_file = std::fopen((file + ".raw").c_str(), "wb");
    log::info("recording {} at {}x{}: {}", file, g_w, g_h, g_file != nullptr);
}

bool devRecording() { return g_file != nullptr; }

class $modify(RecordView, CCEGLView) {
    void swapBuffers() {
        if (g_file && (g_odd = !g_odd)) {  // every other frame of 60 a second
            g_px.resize(static_cast<size_t>(g_w) * g_h * 3);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadBuffer(GL_BACK);
            glReadPixels(0, 0, g_w, g_h, GL_RGB, GL_UNSIGNED_BYTE, g_px.data());
            int const w = g_w / 2, h = g_h / 2;
            g_half.resize(static_cast<size_t>(w) * h * 3);
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) for (int c = 0; c < 3; ++c) {
                auto at = [&](int xx, int yy) { return static_cast<int>(g_px[(static_cast<size_t>(yy) * g_w + xx) * 3 + c]); };
                g_half[(static_cast<size_t>(y) * w + x) * 3 + c] = static_cast<unsigned char>((at(2 * x, 2 * y) + at(2 * x + 1, 2 * y) + at(2 * x, 2 * y + 1) + at(2 * x + 1, 2 * y + 1) + 2) / 4);
            }
            std::fwrite(g_half.data(), 1, g_half.size(), g_file);
            ++g_frames;
            if (--g_left <= 0) devRecordStop();
        }
        CCEGLView::swapBuffers();
    }
};

class $modify(RecordClock, CCScheduler) {
    void update(float dt) {
        // While recording, every frame is 1/60 s of game time, however long it takes to save it.
        if (g_file || std::getenv("YFAD_RECORD")) { this->setTimeScale(1); dt = 1.f / 60; }
        CCScheduler::update(dt);
    }
};

class $modify(RecordPlay, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        static bool once = false;
        if (auto file = std::getenv("YFAD_RECORD"); file && !once && !g_file) {
            once = true;
            auto frames = std::getenv("YFAD_RECORD_FRAMES");
            devRecordStart(file, frames ? std::atoi(frames) : 900);
        }
        return true;
    }
};
