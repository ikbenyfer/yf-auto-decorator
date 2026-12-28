// In-game developer tools, only compiled with -DYFAD_DEVTOOLS=ON.
// YFAD_DEV=dump   : write every object the game knows to YFAD_OUT/objects.tsv
// YFAD_DEV=test   : run tools/SelfTest.cpp
// YFAD_DEV=sheet  : render the ids in YFAD_OUT/ids.txt to contact sheets
#include "Bot.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <fstream>
#include <sstream>
#include <filesystem>
using namespace geode::prelude;

void devSelfTest();
void devOnlineTest();
void devDecoTest();
void devIdeas();
void devUiTest();
void devShow();
void devEffectTest();
void devBossTest();
void devDailyTest();
/// YFAD_SCREEN=1280x800 : the window as big as another screen, for example that of a Steam Deck
void devScreen() {
    int w = 0, h = 0;
    auto text = std::getenv("YFAD_SCREEN");
    if (!text || std::sscanf(text, "%dx%d", &w, &h) != 2) return;
    auto view = CCEGLView::get();
    view->toggleFullScreen(false, false, false);
    view->resizeWindow(w, h);
    view->updateDesignSize(w, h);
    CCDirector::get()->updateScreenScale({static_cast<float>(w), static_cast<float>(h)});
    log::info("screen {} -> {} x {}, points {}", text, view->getFrameSize().width, view->getFrameSize().height, CCDirector::get()->getWinSize().width);
}
void devScreenshot(std::string const& name);
std::string devOut() { auto v = std::getenv("YFAD_OUT"); return v ? v : "."; }

void devScreenshot(std::string const& name) {
    GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
    CCDirector::get()->getRunningScene()->visit();
    std::vector<unsigned char> px(vp[2] * vp[3] * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(vp[0], vp[1], vp[2], vp[3], GL_RGB, GL_UNSIGNED_BYTE, px.data());
    std::ofstream f(devOut() + "/" + name + ".ppm", std::ios::binary);
    f << "P6\n" << vp[2] << " " << vp[3] << "\n255\n";
    for (int y = vp[3] - 1; y >= 0; --y) f.write((char*)&px[y * vp[2] * 3], vp[2] * 3);
}


namespace {
    std::string env(char const* k) { auto v = std::getenv(k); return v ? v : ""; }
    std::string outDir() { return env("YFAD_OUT"); }

    class Driver : public CCNode {
    public:
        std::vector<int> ids; size_t page = 0; int wait = 0; std::vector<Ref<GameObject>> placed;
        static Driver* get() { static Driver* d = nullptr; if (!d) { d = new Driver; d->init(); } return d; }

        void openEditor(float) {
            auto lvl = GameLevelManager::get()->createNewLevel();
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(lvl, false));
            CCScheduler::get()->scheduleSelector(schedule_selector(Driver::run), this, 1.5f, 0, 0.f, false);
        }
        void run(float) {
            auto lel = LevelEditorLayer::get();
            if (!lel) { log::error("no editor"); return; }
            if (env("YFAD_DEV") == "dump") return dump(lel);
            if (env("YFAD_DEV") == "cull") return cull(lel);
            std::ifstream f(outDir() + "/ids.txt"); int i; while (f >> i) ids.push_back(i);
            lel->m_editorUI->setVisible(false);
            CCScheduler::get()->scheduleSelector(schedule_selector(Driver::sheet), this, 0.15f, false);
        }
        /// Real play mode with rectangles of different widths, to see when the game stops drawing them.
        void cull(LevelEditorLayer* lel) {
            std::string s;
            int row = 0;
            for (int w : {30, 300, 900}) for (int dx = 0; dx < 100; dx += 20) {
                s += fmt::format("1,211,2,{},3,{},21,1004,121,1,128,{},129,0.4,24,-5,64,1,67,1;", 2000 + dx, 40 + row * 14, w / 30.f);
                ++row;
            }
            s += "1,3637,2,2000,3,-60,121,1,24,5,128,4,129,4;1,1,2,9000,3,15;";
            lel->createObjectsFromString(s, true, true);
            level = lel->m_level;
            EditorPauseLayer::create(lel)->saveLevel();
            CCDirector::get()->replaceScene(MenuLayer::scene(false));
            CCScheduler::get()->scheduleSelector(schedule_selector(Driver::play), this, 1.f, 0, 0.f, false);
        }
        Ref<GJGameLevel> level; int shot = 0;
        void play(float) {
            CCDirector::get()->replaceScene(PlayLayer::scene(level, false));
            CCScheduler::get()->scheduleSelector(schedule_selector(Driver::watch), this, 0.f, false);
        }
        std::map<GameObject*, bool> seen;
        void watch(float) {
            auto pl = PlayLayer::get();
            if (!pl || !pl->m_player1) return;
            static std::ofstream f(outDir() + "/cull.txt");
            auto cam = pl->m_objectLayer->getPositionX() / -pl->m_objectLayer->getScaleX();
            for (auto o : CCArrayExt<GameObject*>(pl->m_objects)) {
                if (o->m_objectID != 211) continue;
                bool now = o->isVisible() && o->getParent();
                if (std::exchange(seen[o], now) == now) continue;
                f << "x " << o->getPositionX() << " width " << o->getScaleX() * 30 << (now ? " shown" : " hidden") << " at left " << cam << " right " << cam + CCDirector::get()->getWinSize().width / pl->m_objectLayer->getScaleX() << std::endl;
            }
            if (++shot > 2400 || cam > 2600) { std::ofstream(outDir() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); }
        }
        void dump(LevelEditorLayer* lel) {
            std::ofstream f(outDir() + "/objects.tsv");
            f << "id\tframe\ttype\tclass\tdeco\tdeco2\ttrigger\tnotouch\tzlayer\tzorder\tw\th\trw\trh\tbase\tdetail\tblendB\tblendD\tglow\tparticle\tcolorspr\tsolidcolor\tanim\n";
            for (auto const& [id, frame] : ObjectToolbox::sharedState()->m_allKeys) {
                Ref<GameObject> o = lel->createObject(id, {3000, 300}, true);
                if (!o) { f << id << "\t" << frame << "\tNULL\n"; continue; }
                auto r = o->getObjectRect();
                f << id << "\t" << frame << "\t" << (int)o->m_objectType << "\t" << (int)o->m_classType << "\t" << o->m_isDecoration << "\t" << o->m_isDecoration2
                  << "\t" << o->m_isTrigger << "\t" << o->m_isNoTouch << "\t" << (int)o->m_defaultZLayer << "\t" << o->m_defaultZOrder
                  << "\t" << o->getContentSize().width << "\t" << o->getContentSize().height << "\t" << r.size.width << "\t" << r.size.height
                  << "\t" << (o->m_baseColor ? o->m_baseColor->m_defaultColorID : -1) << "\t" << (o->m_detailColor ? o->m_detailColor->m_defaultColorID : -1)
                  << "\t" << o->m_shouldBlendBase << "\t" << o->m_shouldBlendDetail << "\t" << (o->m_glowSprite != nullptr) << "\t" << o->m_hasParticles
                  << "\t" << (o->m_colorSprite != nullptr) << "\t" << o->m_isSolidColorBlock << "\t" << o->m_hasAnimatedChild << "\n"; lel->removeObject(o, true);
            }
            f.close();
            log::info("dump done"); std::ofstream(outDir() + "/done.txt") << "ok";
            TerminateProcess(GetCurrentProcess(), 0);
        }
        void sheet(float) {
            auto lel = LevelEditorLayer::get();
            constexpr int cols = 14, rows = 5; constexpr float cell = 90;
            if (!placed.empty()) {
                devScreenshot("sheet" + std::to_string(page++));
                for (auto& o : placed) lel->removeObject(o, true);
                placed.clear(); lel->m_objectLayer->removeChildByTag(98765);
            }
            size_t start = page * cols * rows;
            if (start >= ids.size()) { std::ofstream(outDir() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); }
            auto win = CCDirector::get()->getWinSize();
            float sc = win.width / (cols * cell);
            lel->m_objectLayer->setScale(sc); lel->m_objectLayer->setPosition({0, 0});
            auto labels = CCNode::create(); labels->setTag(98765); lel->m_objectLayer->addChild(labels, 9999);
            for (size_t i = start; i < std::min(ids.size(), start + cols * rows); ++i) {
                int c = (i - start) % cols, r = (i - start) / cols;
                CCPoint p{c * cell + 45, 135 + (rows - 1 - r) * cell};
                if (auto o = lel->createObject(ids[i], p, true)) placed.push_back(o);
                auto l = CCLabelBMFont::create(std::to_string(ids[i]).c_str(), "bigFont.fnt");
                l->setScale(0.4f); l->setPosition({p.x, p.y + 40}); labels->addChild(l);
            }
        }
    };
}

static void devParticles() {
    auto read = [](int at, std::string const& value) {
        std::string s;
        for (int k = 0; k < 80; ++k) s += (k ? "a" : "") + (k == at ? value : std::string("0"));
        ParticleStruct out;
        GameToolbox::particleStringToStruct(s, out);
        return out;
    };
    constexpr size_t size = offsetof(ParticleStruct, sFrame);
    std::ofstream f(devOut() + "/particles.txt");
    auto const zero = read(-1, "");
    for (int i = 0; i < 80; ++i) {
        auto const a = read(i, "1");
        f << i << ":";
        for (size_t b = 0; b < size; ++b) if (reinterpret_cast<char const*>(&a)[b] != reinterpret_cast<char const*>(&zero)[b]) f << " " << b;
        f << "\n";
    }
    f << "offsets: EmissionRate " << offsetof(ParticleStruct, EmissionRate) << " StartSize " << offsetof(ParticleStruct, StartSize) << " EndSize " << offsetof(ParticleStruct, EndSize) << " FadeIn " << offsetof(ParticleStruct, FadeInTime)
      << " StartRadius " << offsetof(ParticleStruct, StartRadius) << " EmitterMode " << offsetof(ParticleStruct, EmitterMode) << " additive " << offsetof(ParticleStruct, isBlendAdditive) << " idx " << offsetof(ParticleStruct, customParticleIdx) << " uniform " << offsetof(ParticleStruct, uniformColorMode)
      << " friction " << offsetof(ParticleStruct, frictionPos) << " respawn " << offsetof(ParticleStruct, respawn) << " order " << offsetof(ParticleStruct, orderSensitive) << " rgbsync " << offsetof(ParticleStruct, startRGBVarSync) << " frictionSize " << offsetof(ParticleStruct, frictionSize) << "\n";
    auto object = ParticleGameObject::create();
    f << "default: " << std::string(object->getSaveString(nullptr)) << "\n";
    f.close();
    std::ofstream(devOut() + "/done.txt") << "ok";
}

class $modify(MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        static bool once = false;
        if (!once && !env("YFAD_DEV").empty()) {
            once = true;
            if (env("YFAD_DEV") == "particles") { devParticles(); return true; }  // which number of a particle string means what
            if (env("YFAD_DEV") == "test") { devSelfTest(); return true; }
            if (env("YFAD_DEV") == "phys") { devPhysics(); return true; }
            if (env("YFAD_DEV") == "platphys") { devPlatformerPhysics(); return true; }
            if (env("YFAD_DEV") == "songs") { devSongs(); return true; }
            if (env("YFAD_DEV") == "platformer") { devPlatformerPlay(); return true; }
            if (env("YFAD_DEV") == "switch") { devSwitches(); return true; }
            if (env("YFAD_DEV") == "online" || env("YFAD_DEV") == "update" || env("YFAD_DEV") == "leave" || env("YFAD_DEV") == "keys") { devOnlineTest(); return true; }
            if (env("YFAD_DEV") == "elements") { devElements(); return true; }
            if (env("YFAD_DEV") == "orbs") { devOrbs(); return true; }
            if (env("YFAD_DEV") == "effects") { devEffectTest(); return true; }
            if (env("YFAD_DEV") == "boss") { devBossTest(); return true; }
            if (env("YFAD_DEV") == "daily") { devDailyTest(); return true; }
            if (env("YFAD_DEV") == "deco") { devDecoTest(); return true; }
            if (env("YFAD_DEV") == "ideas") { devIdeas(); return true; }
            if (env("YFAD_DEV") == "ui") { devUiTest(); return true; }
            if (env("YFAD_DEV") == "show") { devShow(); return true; }
            if (env("YFAD_DEV") == "build") { devBuildTest(); return true; }
            if (env("YFAD_DEV") == "bot") { devBuiltLevels(); return true; }
            if (env("YFAD_DEV") == "echo") { devEcho(); return true; }
            if (env("YFAD_DEV") == "spiders") { devSpiders(); return true; }
            CCScheduler::get()->scheduleSelector(schedule_selector(Driver::openEditor), Driver::get(), 2.f, 0, 0.f, false);
        }
        return true;
    }
};
