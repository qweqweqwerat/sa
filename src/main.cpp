#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <thread>

using namespace geode::prelude;

static bool s_deaf = false;

static void sendKey(WORD vk, bool up) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
    SendInput(1, &in, sizeof(INPUT));
}

// Toggles Discord deafen (Ctrl+9) without freezing the game
static void setDeaf(bool value) {
    if (s_deaf == value) return;
    s_deaf = value;
    std::thread([] {
        sendKey(VK_CONTROL, false);
        sendKey('9', false);
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        sendKey('9', true);
        sendKey(VK_CONTROL, true);
    }).detach();
}

// One saved percent per level; 0 means off
static std::string levelKey(GJGameLevel* level) {
    int id = level->m_levelID.value();
    if (id > 0) return fmt::format("level-{}", id);
    return "local-" + std::string(level->m_levelName);
}

static int getTarget(GJGameLevel* level) {
    return static_cast<int>(Mod::get()->getSavedValue<int64_t>(levelKey(level), 0));
}

class $modify(PlayLayer) {
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (m_isPracticeMode || m_isTestMode || m_hasCompletedLevel) return;
        if (m_player1->m_isDead) return setDeaf(false);
        int target = getTarget(m_level);
        if (target > 0 && this->getCurrentPercent() >= target) setDeaf(true);
    }
    void resetLevel() {
        setDeaf(false);
        PlayLayer::resetLevel();
    }
    void levelComplete() {
        setDeaf(false);
        PlayLayer::levelComplete();
    }
    void onQuit() {
        setDeaf(false);
        PlayLayer::onQuit();
    }
};

class $modify(MutePause, PauseLayer) {
    struct Fields {
        CCLabelBMFont* label = nullptr;
    };

    void customSetup() {
        PauseLayer::customSetup();
        if (!PlayLayer::get()) return;

        float top = CCDirector::get()->getWinSize().height;

        auto label = CCLabelBMFont::create("", "bigFont.fnt");
        label->setScale(0.4f);
        label->setPosition({70.f, top - 18.f});
        this->addChild(label);
        m_fields->label = label;

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu);

        int steps[] = {-10, -1, 1, 10};
        float x = 22.f;
        for (int step : steps) {
            auto text = fmt::format("{:+}", step);
            auto sprite = ButtonSprite::create(text.c_str());
            sprite->setScale(0.45f);
            auto button = CCMenuItemSpriteExtra::create(
                sprite, this, menu_selector(MutePause::onStep));
            button->setTag(step);
            button->setPosition({x, top - 40.f});
            menu->addChild(button);
            x += 32.f;
        }
        this->refresh();
    }

    void onStep(CCObject* sender) {
        auto level = PlayLayer::get()->m_level;
        int value = std::clamp(getTarget(level) + sender->getTag(), 0, 99);
        Mod::get()->setSavedValue<int64_t>(levelKey(level), value);
        this->refresh();
    }

    void refresh() {
        int value = getTarget(PlayLayer::get()->m_level);
        auto text = value ? fmt::format("Mute at: {}%", value) : std::string("Mute: OFF");
        m_fields->label->setString(text.c_str());
    }
};
