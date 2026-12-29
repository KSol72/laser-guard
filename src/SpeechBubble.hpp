#pragma once

#include <Geode/Geode.hpp>

#include "Lines.hpp"

// A comic speech bubble. The node's position is the tip of the tail.
class SpeechBubble final : public cocos2d::CCNode {
public:
    // Which way the tail points.
    enum class Tail { Right, Down };

    static SpeechBubble* create() {
        auto node = new SpeechBubble();
        if (node->init()) {
            node->autorelease();
            return node;
        }
        delete node;
        return nullptr;
    }

    // Says something all at once.
    void say(std::string text, float seconds, float maxWidth) {
        this->say(std::vector<guard::SpeechPart> { { std::move(text), 0.f, 0.f } }, seconds, maxWidth, Tail::Right);
    }

    // Says something piece by piece. `seconds` counts from the first word and `time` is
    // where in the speech to begin.
    void say(std::vector<guard::SpeechPart> parts, float seconds, float maxWidth, Tail tail, float time = 0.f) {
        using namespace cocos2d;

        if (m_label) m_label->removeFromParent();
        m_label = nullptr;
        m_parts = std::move(parts);
        m_tail = tail;

        auto const text = guard::fullText(m_parts);
        auto label = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
        if (!label) return this->stop();
        if (label->getContentSize().width * TEXT_SCALE > maxWidth) {
            label = CCLabelBMFont::create(text.c_str(), "chatFont.fnt", maxWidth / TEXT_SCALE, kCCTextAlignmentCenter);
            if (!label) return this->stop();
        }
        label->setScale(TEXT_SCALE);
        label->setColor({ 28, 24, 34 });
        this->addChild(label, 2);
        m_label = label;

        m_size = label->getScaledContentSize() + CCSize { 16.f, 11.f };
        m_size.width = std::max(m_size.width, MIN_SIZE);
        m_size.height = std::max(m_size.height, MIN_SIZE);
        m_box->setContentSize(m_size / BOX_SCALE);
        m_tailSprite->setRotation(tail == Tail::Down ? 90.f : 0.f);

        m_time = time;
        m_end = m_parts.front().start + seconds;
        m_talking = true;
        this->place(0.f);
        this->tick(0.f);
    }

    void stop() {
        m_talking = false;
        this->setVisible(false);
    }

    bool isTalking() const { return m_talking; }
    cocos2d::CCSize getSize() const { return m_size; }
    // How far the box is away from the tip of the tail.
    static constexpr float getReach() { return TAIL_LENGTH - OUTLINE; }

    // Moves the box along its side of the tail, so it can stay on screen.
    void place(float shift) {
        float const reach = getReach();
        cocos2d::CCPoint box;
        cocos2d::CCPoint tail;
        if (m_tail == Tail::Right) {
            float const room = std::max(0.f, m_size.height / 2.f - TAIL_ROOM);
            box = ccp(-reach - m_size.width / 2.f, std::clamp(shift, -room, room));
            tail = ccp(-TAIL_LENGTH, 0.f);
        }
        else {
            float const room = std::max(0.f, m_size.width / 2.f - TAIL_ROOM);
            box = ccp(std::clamp(shift, -room, room), reach + m_size.height / 2.f);
            tail = ccp(0.f, TAIL_LENGTH);
        }
        m_box->setPosition(box);
        m_tailSprite->setPosition(tail);
        if (m_label) m_label->setPosition(box);
    }

    void tick(float dt) {
        if (!m_talking) return;
        m_time += dt;
        if (m_time >= m_end) return this->stop();

        float const age = m_time - m_parts.front().start;
        this->setVisible(age >= 0.f);
        if (age < 0.f) return;

        // Pops in with a little bounce and shrinks away at the end.
        float const in = std::min(1.f, age / 0.2f) - 1.f;
        float const out = std::min(1.f, (m_end - m_time) / 0.12f);
        this->setScale(std::max(0.01f, (1.f + 2.7f * in * in * in + 1.7f * in * in) * out));

        auto const letters = m_label->getChildrenCount();
        auto const shown = static_cast<unsigned>(std::ceil(guard::spokenShare(m_parts, m_time) * static_cast<float>(letters)));
        unsigned index = 0;
        for (auto letter : geode::cocos::CCArrayExt<cocos2d::CCNode*>(m_label->getChildren())) {
            letter->setVisible(index++ < shown);
        }
    }

private:
    static constexpr float TEXT_SCALE = 0.62f;
    static constexpr float BOX_SCALE = 0.55f;
    static constexpr float MIN_SIZE = 20.f;
    // Sizes of bubble.png and bubble-tail.png in game.
    static constexpr float TAIL_LENGTH = 28.f * BOX_SCALE;
    static constexpr float OUTLINE = 2.6f * BOX_SCALE;
    static constexpr float TAIL_ROOM = 12.f;

    cocos2d::extension::CCScale9Sprite* m_box = nullptr;
    cocos2d::CCSprite* m_tailSprite = nullptr;
    cocos2d::CCLabelBMFont* m_label = nullptr;
    std::vector<guard::SpeechPart> m_parts;
    cocos2d::CCSize m_size;
    Tail m_tail = Tail::Right;
    float m_time = 0.f;
    float m_end = 0.f;
    bool m_talking = false;

    bool init() override {
        using namespace geode::prelude;

        if (!CCNode::init()) return false;
        m_box = CCScale9Sprite::create("bubble.png"_spr);
        m_tailSprite = CCSprite::create("bubble-tail.png"_spr);
        if (!m_box || !m_tailSprite) return false;

        m_box->setScale(BOX_SCALE);
        this->addChild(m_box);
        m_tailSprite->setScale(BOX_SCALE);
        m_tailSprite->setAnchorPoint({ 0.f, 0.5f });
        this->addChild(m_tailSprite, 1);
        this->setVisible(false);
        return true;
    }
};
