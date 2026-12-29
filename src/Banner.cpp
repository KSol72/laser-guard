// The banner at the top of the settings page. It is a setting without a value.

#include <Geode/Geode.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/utils/random.hpp>

#include "Lines.hpp"
#include "SpeechBubble.hpp"

using namespace geode::prelude;

namespace {
    constexpr float BANNER_HEIGHT = 58.f;
    constexpr float COACH_SIZE = 56.f;
    // Next to his mouth, where the speech bubble points at.
    constexpr float COACH_MOUTH_X = 0.29f;
    constexpr float COACH_MOUTH_Y = 0.41f;
    constexpr float BANNER_TEXT_WIDTH = 150.f;

    class BannerNode final : public SettingNodeV3 {
    public:
        static BannerNode* create(std::shared_ptr<SettingV3> setting, float width) {
            auto node = new BannerNode();
            if (node->init(std::move(setting), width)) {
                node->autorelease();
                return node;
            }
            delete node;
            return nullptr;
        }

        bool hasUncommittedChanges() const override { return false; }
        bool hasNonDefaultValue() const override { return false; }

    protected:
        void onCommit() override {}
        void onResetToDefault() override {}

        bool init(std::shared_ptr<SettingV3> setting, float width) {
            if (!SettingNodeV3::init(std::move(setting), width)) return false;
            this->setContentSize({ width, BANNER_HEIGHT });
            this->getNameLabel()->setVisible(false);

            // A red glow behind him that fades out to the left.
            if (auto glow = CCLayerGradient::create({ 60, 10, 10, 60 }, { 200, 30, 20, 150 }, { 1.f, 0.f })) {
                glow->setContentSize({ width, BANNER_HEIGHT });
                this->addChild(glow);
            }
            this->addText("by KSol72", "goldFont.fnt", 0.5f, 37.f);
            this->addText("Discord: KSol", "bigFont.fnt", 0.32f, 20.f);

            if (auto coach = CCSprite::create("guard-calm.png"_spr)) {
                coach->setAnchorPoint({ 1.f, 0.f });
                coach->setScale(COACH_SIZE / coach->getContentSize().height);
                coach->setPosition({ width, 0.f });
                this->addChild(coach, 1);
            }
            if (auto bubble = SpeechBubble::create()) {
                std::span<char const* const> const lines = guard::lines::SETTINGS;
                std::string text = lines[random::nextU64() % lines.size()];
                bubble->setPosition({ width - COACH_SIZE * (1.f - COACH_MOUTH_X), COACH_SIZE * COACH_MOUTH_Y });
                this->addChild(bubble, 2);
                // Nothing moves here, so it starts after the bubble has popped in and never ends.
                bubble->say({ { std::move(text), 0.f, 0.f } }, 10.f, BANNER_TEXT_WIDTH, SpeechBubble::Tail::Right, 1.f);
                bubble->place(BANNER_HEIGHT / 2.f - bubble->getPositionY());
            }
            this->updateState(nullptr);
            return true;
        }

    private:
        void addText(char const* text, char const* font, float scale, float y) {
            auto label = CCLabelBMFont::create(text, font);
            if (!label) return;
            label->setAnchorPoint({ 0.f, 0.5f });
            label->setScale(scale);
            label->setPosition({ 10.f, y });
            this->addChild(label, 1);
        }
    };

    class BannerSetting final : public SettingV3 {
    public:
        static Result<std::shared_ptr<SettingV3>> parse(std::string key, std::string modID, matjson::Value const& json) {
            auto setting = std::make_shared<BannerSetting>();
            auto root = checkJson(json, "BannerSetting");
            setting->init(std::move(key), std::move(modID), root);
            root.checkUnknownKeys();
            return root.ok(std::static_pointer_cast<SettingV3>(setting));
        }

        bool load(matjson::Value const&) override { return true; }
        bool save(matjson::Value&) const override { return true; }
        bool isDefaultValue() const override { return true; }
        void reset() override {}
        SettingNodeV3* createNode(float width) override { return BannerNode::create(shared_from_this(), width); }
    };
}

$on_mod(Loaded) {
    if (auto result = Mod::get()->registerCustomSettingType("banner", &BannerSetting::parse); result.isErr()) {
        log::warn("Unable to add the banner to the settings: {}", result.unwrapErr());
    }
}
