#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include <fstream>
#include <vector>
#include <string>
#include <algorithm>

using namespace geode::prelude;

namespace {
    struct FrameSample {
        unsigned long long frame;
        float dt, x, y, rotation, scaleX, scaleY;
        bool visible;
    };
    struct InputEvent {
        unsigned long long frame;
        int button;
        bool down;
        bool player1;
    };

    std::vector<FrameSample> g_frames;
    std::vector<InputEvent> g_inputs;
    unsigned long long g_frame = 0;
    unsigned long long g_replayFrame = 0;
    size_t g_inputCursor = 0;
    bool g_recording = false;
    bool g_replaying = false;
    bool g_loop = false;
    bool g_injectedInput = false;
    std::string g_status = "IDLE";

    void setStatus(char const* status) {
        g_status = status;
        log::info("[GDFR] {}", status);
    }

    void beginRecord() {
        g_frames.clear();
        g_inputs.clear();
        g_frame = 0;
        g_recording = true;
        g_replaying = false;
        setStatus("REC");
    }

    void stopCapture() {
        g_recording = false;
        g_replaying = false;
        setStatus("STOP");
    }

    void saveCapture() {
        auto path = Mod::get()->getSaveDir() / "recording.gdfr";
        std::ofstream out(path.string(), std::ios::trunc);
        if (!out) {
            setStatus("SAVE ERROR");
            return;
        }
        out << "GDFR 1\nFRAMES " << g_frames.size() << '\n';
        for (auto const& f : g_frames) {
            out << f.frame << '\t' << f.dt << '\t' << f.x << '\t' << f.y
                << '\t' << f.rotation << '\t' << f.scaleX << '\t'
                << f.scaleY << '\t' << (f.visible ? 1 : 0) << '\n';
        }
        out << "INPUTS " << g_inputs.size() << '\n';
        for (auto const& e : g_inputs) {
            out << e.frame << '\t' << e.button << '\t' << (e.down ? 1 : 0)
                << '\t' << (e.player1 ? 1 : 0) << '\n';
        }
        setStatus("SAVED");
    }

    bool loadCapture() {
        auto path = Mod::get()->getSaveDir() / "recording.gdfr";
        std::ifstream in(path.string());
        std::string magic, section;
        int version = 0;
        size_t count = 0;
        std::vector<FrameSample> frames;
        std::vector<InputEvent> inputs;
        if (!(in >> magic >> version) || magic != "GDFR" || version != 1)
            return false;
        if (!(in >> section >> count) || section != "FRAMES" || count > 5000000)
            return false;
        for (size_t i = 0; i < count; ++i) {
            FrameSample f{};
            int visible = 1;
            if (!(in >> f.frame >> f.dt >> f.x >> f.y >> f.rotation
                    >> f.scaleX >> f.scaleY >> visible)) return false;
            f.visible = visible != 0;
            frames.push_back(f);
        }
        if (!(in >> section >> count) || section != "INPUTS" || count > 5000000)
            return false;
        for (size_t i = 0; i < count; ++i) {
            InputEvent e{};
            int down = 0, player1 = 1;
            if (!(in >> e.frame >> e.button >> down >> player1)) return false;
            e.down = down != 0;
            e.player1 = player1 != 0;
            inputs.push_back(e);
        }
        g_frames = std::move(frames);
        g_inputs = std::move(inputs);
        setStatus("LOADED");
        return true;
    }

    void beginReplay() {
        if (g_frames.empty() && !loadCapture()) {
            setStatus("NO RECORDING");
            return;
        }
        if (g_frames.empty()) {
            setStatus("EMPTY RECORDING");
            return;
        }
        g_recording = false;
        g_replaying = true;
        g_replayFrame = 0;
        g_inputCursor = 0;
        setStatus("PLAY");
    }
}

class $modify(GDFRPlayLayer, PlayLayer) {
    void onEnter() {
        PlayLayer::onEnter();

        auto menu = CCMenu::create();
        menu->setID("gdfr-control-menu");

        auto rec = CCMenuItemFont::create("REC", this, menu_selector(GDFRPlayLayer::onGDFRRecord));
        auto stop = CCMenuItemFont::create("STOP", this, menu_selector(GDFRPlayLayer::onGDFRStop));
        auto save = CCMenuItemFont::create("SAVE", this, menu_selector(GDFRPlayLayer::onGDFRSave));
        auto load = CCMenuItemFont::create("LOAD", this, menu_selector(GDFRPlayLayer::onGDFRLoad));
        auto play = CCMenuItemFont::create("PLAY", this, menu_selector(GDFRPlayLayer::onGDFRPlay));
        auto loop = CCMenuItemFont::create("LOOP", this, menu_selector(GDFRPlayLayer::onGDFRLoop));

        menu->addChild(rec);
        menu->addChild(stop);
        menu->addChild(save);
        menu->addChild(load);
        menu->addChild(play);
        menu->addChild(loop);
        menu->alignItemsVerticallyWithPadding(3.f);

        auto size = CCDirector::sharedDirector()->getWinSize();
        menu->setPosition({size.width - 42.f, size.height * 0.55f});
        this->addChild(menu, 1000);
    }

    void onGDFRRecord(CCObject*) { beginRecord(); }
    void onGDFRStop(CCObject*) { stopCapture(); }
    void onGDFRSave(CCObject*) { saveCapture(); }
    void onGDFRLoad(CCObject*) {
        if (!loadCapture()) setStatus("LOAD ERROR");
    }
    void onGDFRPlay(CCObject*) { beginReplay(); }
    void onGDFRLoop(CCObject*) {
        g_loop = !g_loop;
        setStatus(g_loop ? "LOOP ON" : "LOOP OFF");
    }

    void update(float dt) {
        PlayLayer::update(dt);

        if (g_recording) {
            // One telemetry sample per PlayLayer update. Position/transform is
            // not a complete snapshot of the physics engine.
            if (m_player1) {
                auto p = m_player1->getPosition();
                g_frames.push_back(FrameSample{
                    g_frame, dt, p.x, p.y, m_player1->getRotation(),
                    m_player1->getScaleX(), m_player1->getScaleY(),
                    m_player1->isVisible()
                });
            }
            ++g_frame;
        }

        if (g_replaying) {
            while (g_inputCursor < g_inputs.size() &&
                   g_inputs[g_inputCursor].frame == g_replayFrame) {
                auto const& e = g_inputs[g_inputCursor++];
                g_injectedInput = true;
                this->handleButton(e.down, e.button, e.player1);
                g_injectedInput = false;
            }

            ++g_replayFrame;
            if (g_replayFrame >= g_frames.size()) {
                if (g_loop) {
                    g_replayFrame = 0;
                    g_inputCursor = 0;
                } else {
                    g_replaying = false;
                    setStatus("PLAY FINISHED");
                }
            }
        }
    }
};

class $modify(GDFRGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (g_recording && !g_injectedInput) {
            g_inputs.push_back(InputEvent{g_frame, button, down, isPlayer1});
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

$on_mod(Loaded) {
    log::info("GD Frame Recorder loaded (prototype).");
}
