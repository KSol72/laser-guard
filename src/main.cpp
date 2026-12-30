#include <Geode/Geode.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/random.hpp>

#include <eclipse.eclipse-menu/modules.hpp>
#include <legowiifun.cheat_api/cheatAPI.hpp>
#include "LaserShow.hpp"
#include "Lines.hpp"
#include "SpeechBubble.hpp"
#include "Touch.hpp"

using namespace geode::prelude;

namespace {
    // Settings are read every frame, so they are cached here.
    bool s_enabled = true;
    bool s_onlyOnDeath = false;
    bool s_offInPractice = false;
    bool s_insideCrop = false;
    float s_size = 1.f;
    float s_volume = 1.f;
    bool s_lasers = true;
    float s_respawnTime = 2.f;
    bool s_onlyKiller = false;
    bool s_stayDestroyed = false;
    bool s_rampageEnabled = true;
    int s_rampageOdds = 10;
    bool s_celebrate = true;
    bool s_celebrateSound = true;
    float s_celebrateVolume = 2.f;
    asp::fs::Path s_celebrateFile;
    bool s_speech = true;
    bool s_speechIdle = true;

    // Calls the function with the current value now and again whenever it changes.
    template <class T, class F>
    void onSetting(char const* key, F callback) {
        callback(Mod::get()->getSettingValue<T>(key));
        listenForSettingChanges<T>(key, F(callback));
    }

    // The level that is currently standing still, if any.
    GJBaseGameLayer* s_frozenLayer = nullptr;

    // Where his eyes are in guard-angry.png (from the left and from the bottom).
    constexpr float EYES_X[2] = { 0.409f, 0.5875f };
    constexpr float EYES_Y = 0.5675f;
    // Next to his mouth, where the speech bubble points at.
    constexpr float MOUTH_X = 0.29f;
    constexpr float MOUTH_Y = 0.41f;
    // Above the halo and behind his head in guard-angel.png.
    constexpr float HALO_Y = 0.81f;
    constexpr float HEAD_Y = 0.42f;

    constexpr float BASE_SCALE = 0.45f;
    // Between the speech bubble and the edges of the screen.
    constexpr float MARGIN = 4.f;
    // In front of the level and its labels, behind the level complete screen (1001).
    constexpr int Z_ORDER = 990;
    constexpr int Z_ORDER_WIN = 1002;

    // The game runs an action on PlayLayer that waits and then respawns the player. It has no name,
    // only this tag, with which the game itself finds it again. If a game update changes the tag,
    // the player still respawns, just always after the game's normal time.
    constexpr int RESPAWN_TAG = 16;
    // How long explosion.wav is.
    constexpr float EXPLOSION_LENGTH = 0.85f;
}

$on_mod(Loaded) {
    onSetting<bool>("enabled", [](bool value) { s_enabled = value; });
    onSetting<bool>("only-on-death", [](bool value) { s_onlyOnDeath = value; });
    onSetting<bool>("practice-disabled", [](bool value) { s_offInPractice = value; });
    onSetting<bool>("inside-crop", [](bool value) { s_insideCrop = value; });
    onSetting<double>("size", [](double value) { s_size = static_cast<float>(value); });
    onSetting<bool>("lasers", [](bool value) { s_lasers = value; });
    onSetting<double>("volume", [](double value) { s_volume = static_cast<float>(value); });
    onSetting<double>("respawn-time", [](double value) { s_respawnTime = static_cast<float>(value); });
    onSetting<bool>("only-killer", [](bool value) { s_onlyKiller = value; });
    onSetting<bool>("stay-destroyed", [](bool value) { s_stayDestroyed = value; });
    onSetting<bool>("rampage-enabled", [](bool value) { s_rampageEnabled = value; });
    onSetting<int64_t>("rampage-odds", [](int64_t value) { s_rampageOdds = static_cast<int>(value); });
    onSetting<bool>("celebrate", [](bool value) { s_celebrate = value; });
    onSetting<bool>("celebrate-sound", [](bool value) { s_celebrateSound = value; });
    onSetting<double>("celebrate-volume", [](double value) { s_celebrateVolume = static_cast<float>(value); });
    onSetting<asp::fs::Path>("celebrate-file", [](asp::fs::Path const& value) { s_celebrateFile = value; });
    onSetting<bool>("speech", [](bool value) { s_speech = value; });
    onSetting<bool>("speech-idle", [](bool value) { s_speechIdle = value; });
}

// The guy in the corner. Also runs everything that happens after a death or a win.
class GuardNode final : public CCNode, public guard::Events, public guard::Canvas {
public:
    static GuardNode* create(PlayLayer* layer) {
        auto node = new GuardNode();
        if (node->init(layer)) {
            node->autorelease();
            return node;
        }
        delete node;
        return nullptr;
    }

    ~GuardNode() override {
        if (s_frozenLayer == m_layer) s_frozenLayer = nullptr;
    }

    // Practice mode can be switched on and off in the middle of a level.
    bool isActive() const { return s_enabled && !(s_offInPractice && m_layer->m_isPracticeMode); }
    // He never says anything in practice mode.
    bool canTalk() const { return s_speech && !m_layer->m_isPracticeMode; }
    bool isFrozen() const { return m_frozen; }
    // The guard decides when to respawn while this is true.
    bool isHoldingRespawn() const { return m_firing || m_respawnWaiting; }

    // `effects` are the nodes of the game's own death effect. The lasers replace it. `popups` are
    // its "New Best" and similar texts, which play after the lasers.
    void onDeath(
        PlayerObject* player, GameObject* killer, GLubyte opacity,
        std::vector<Ref<CCNode>> const& effects, std::vector<Ref<CCNode>> popups
    ) {
        this->restoreObjects();
        float const percent = this->getPercent();

        m_player = player;
        m_opacityAfterDeath = player->getOpacity();
        player->setOpacity(opacity);
        for (auto& node : effects) node->setVisible(false);
        m_popups = std::move(popups);
        // Falling out of the level has no object.
        bool const hasKiller = killer && killer != m_layer->m_anticheatSpike && killer != player;
        m_killer = hasKiller ? killer : nullptr;
        m_rampage = s_rampageEnabled && random::chance(1.0 / std::max(1, s_rampageOdds));
        // The player dies in the middle of a frame. Objects that are being moved only get to
        // their new place on the screen at the end of it, so he aims after that.
        m_aiming = true;

        this->setMood(Mood::Angry);
        this->talkAfterDeath(percent, m_rampage);
        this->freeze();
    }

    // In practice mode and without lasers he only gets angry. The game goes on and respawns the
    // player as usual.
    void onDeathWithoutLasers() {
        this->setMood(Mood::Angry);
        this->talkAfterDeath(this->getPercent(), false);
    }

    // Called right before an attempt starts.
    void onReset() {
        m_respawnWaiting = false;
        m_aiming = false;
        m_show.clear();
        this->endFreeze();
        this->restoreObjects();
        if (s_enabled && s_lasers && s_stayDestroyed) {
            // The setting may have been off when something vital was destroyed.
            std::ranges::copy_if(m_destroyed, std::back_inserter(m_gone), [](auto object) { return !isVital(object); });
        }
        else {
            this->bringBack();
        }
        m_destroyed.clear();
        if (m_mood == Mood::Angel) m_bubble->stop();
        this->setMood(Mood::Calm);
        this->redraw();
    }

    // The level was beaten.
    void onWin() {
        if (m_mood == Mood::Angel) return;
        this->setMood(Mood::Angel);

        bool const sound = s_celebrateSound && this->playCelebration();
        m_bubble->stop();
        if (!this->canTalk()) return;
        // The text is timed to the built-in audio. Without it there is no voice to wait for.
        auto const level = m_layer->m_level;
        auto speech = guard::winSpeech(level ? std::string_view(level->m_levelName) : std::string_view());
        float const begin = sound && !hasCustomCelebration() ? 0.f : speech.front().start - 0.6f;
        m_bubble->say(std::move(speech), 15.f, 130.f, SpeechBubble::Tail::Down, begin);
        this->updateLayout();
    }

    // Closing the pause menu makes everything move again.
    void freezeAgain() {
        this->pauseLevel();
        if (m_firing) this->pauseTimers();
    }

    // The game shows objects again on its own when they are near the screen.
    void keepObjectsHidden() {
        for (auto object : m_hidden) {
            if (object->isVisible()) object->setVisible(false);
        }
        // The game does the same to blocks that break: they can't be touched and don't appear
        // again. A new attempt and some triggers reset that.
        for (auto object : m_gone) {
            object->m_isDisabled = true;
            object->m_isDisabled2 = true;
            if (object->isVisible()) object->setVisible(false);
        }
    }

    // Whether this attempt is missing objects that were destroyed in an earlier one.
    bool isMissingObjects() const { return !m_gone.empty(); }

    void update(float dt) override {
        bool const active = this->isActive();
        this->setVisible(active);
        if (!active) {
            m_aiming = false;
            if (m_firing) this->finish();
            if (m_respawnWaiting) this->respawn();
            this->endFreeze();
            m_show.clear();
            m_bubble->stop();
            this->redraw();
            return;
        }

        m_moodTime += dt;
        if (!this->canTalk() || (s_onlyOnDeath && m_mood == Mood::Calm)) m_bubble->stop();
        m_bubble->tick(dt);
        this->talkWhilePlaying(dt);

        if (std::exchange(m_aiming, false)) this->aim();
        bool const wasPlaying = m_show.isPlaying();
        m_show.update(std::min(dt, 0.1f), *this);
        this->updateLayout();
        this->shakeLevel();
        this->redraw();
        m_untilRespawn -= dt;
        m_explosionAge += dt;
        if (wasPlaying && !m_show.isPlaying()) this->finish();
        if (m_respawnWaiting && m_untilRespawn <= 0.f) this->respawn();
    }

    void onDestroyed(size_t target) override {
        this->destroyObject(m_objects[target]);
        // Everything around the player goes down together with what killed them.
        if (target == 0) {
            for (auto object : m_nearby) this->destroyObject(object);
            m_destroyed.insert(m_destroyed.end(), m_unseen.begin(), m_unseen.end());
        }
    }

    void onSound(guard::Sound sound, float speed, float volume) override {
        if (s_volume <= 0.f) return;
        // Faster lasers sound faster too, but only so much that they can still be recognized.
        float const pace = m_show.getSpeed();
        bool const explosion = sound == guard::Sound::Explosion;
        if (sound == guard::Sound::Charge && pace > 3.f) return;
        speed *= std::clamp(pace, 0.7f, explosion ? 1.25f : 1.8f);
        FMODAudioEngine::sharedEngine()->playEffect(soundFile(sound), speed, 0.f, volume * s_volume);
        if (explosion) {
            m_explosionAge = 0.f;
            m_explosionSpeed = speed;
            m_explosionVolume = volume * s_volume;
        }
    }

    void dot(guard::Vec pos, float radius, guard::Color color, float alpha, bool glow) override {
        if (radius <= 0.f || alpha <= 0.f) return;
        (glow ? m_glow : m_solid)->drawDot({ pos.x, pos.y }, radius, toColor(color, alpha));
    }

    void line(guard::Vec from, guard::Vec to, float radius, guard::Color color, float alpha, bool glow) override {
        if (radius <= 0.f || alpha <= 0.f) return;
        (glow ? m_glow : m_solid)->drawSegment({ from.x, from.y }, { to.x, to.y }, radius, toColor(color, alpha));
    }

private:
    enum class Mood { Calm, Angry, Angel };

    PlayLayer* m_layer = nullptr;
    CCSprite* m_calm = nullptr;
    CCSprite* m_angry = nullptr;
    CCSprite* m_angel = nullptr;
    CCSprite* m_rays = nullptr;
    Mood m_mood = Mood::Calm;
    float m_moodTime = 0.f;

    SpeechBubble* m_bubble = nullptr;
    guard::LinePicker m_lines;
    float m_untilTalk = 1.2f;
    bool m_greeted = false;

    CCDrawNode* m_solid = nullptr;
    CCDrawNode* m_glow = nullptr;
    guard::LaserShow m_show;
    guard::Vec m_eyes[2];
    bool m_drawn = false;

    // Level objects live as long as the level, which outlives this node.
    std::vector<GameObject*> m_objects;
    std::vector<GameObject*> m_nearby;
    std::vector<GameObject*> m_unseen;
    std::vector<GameObject*> m_hidden;
    // Everything that was destroyed in this attempt, and in the earlier ones if it stays destroyed.
    std::vector<GameObject*> m_destroyed;
    std::vector<GameObject*> m_gone;

    // What the player died to, if it was an object.
    GameObject* m_killer = nullptr;
    bool m_rampage = false;
    bool m_aiming = false;

    // The level stands still from the death until the next attempt.
    bool m_frozen = false;
    // The lasers are busy. Until they are done, the game's timers and texts wait too.
    bool m_firing = false;
    bool m_respawnWaiting = false;
    float m_untilRespawn = 0.f;
    // The last explosion that was heard.
    float m_explosionAge = EXPLOSION_LENGTH;
    float m_explosionSpeed = 1.f;
    float m_explosionVolume = 1.f;
    bool m_shakeAllowed = true;
    std::vector<Ref<CCNode>> m_paused;
    std::vector<Ref<CCNode>> m_popups;
    std::vector<Ref<CCNode>> m_pausedPopups;
    std::vector<std::pair<CCNode*, CCPoint>> m_shaken;
    PlayerObject* m_player = nullptr;
    GLubyte m_opacityAfterDeath = 0;

    static char const* soundFile(guard::Sound sound) {
        switch (sound) {
            case guard::Sound::Charge: return "charge.wav"_spr;
            case guard::Sound::Laser: return "laser.wav"_spr;
            case guard::Sound::Explosion: return "explosion.wav"_spr;
            default: return "rampage.wav"_spr;
        }
    }

    static bool hasCustomCelebration() { return s_celebrateFile.isFile(); }

    static std::string celebrationFile() {
        if (hasCustomCelebration()) return s_celebrateFile.string();
        return "celebration.wav"_spr;
    }

    // Returns whether there is something to hear.
    bool playCelebration() {
        auto engine = FMODAudioEngine::sharedEngine();
        float const sfxVolume = engine->m_sfxVolume;
        if (sfxVolume <= 0.f || s_celebrateVolume <= 0.f) return false;

        // The in-game SFX volume is applied on top. Together they must not exceed 1, because
        // that would only make it crackle.
        float const volume = std::min(s_celebrateVolume, 1.f / sfxVolume);
        int const id = engine->playEffect(celebrationFile(), 1.f, 0.f, volume);
        // The game itself plays nothing louder than 2.
        if (volume > 2.f) {
            if (auto channel = engine->channelForChannelID(id)) channel->setVolume(volume);
        }
        return true;
    }

    static ccColor4F toColor(guard::Color color, float alpha) {
        // Draw nodes expect colors that are already multiplied by their alpha.
        return { color.r * alpha, color.g * alpha, color.b * alpha, alpha };
    }

    bool init(PlayLayer* layer) {
        if (!CCNode::init()) return false;
        m_layer = layer;
        this->setID("guard"_spr);

        m_calm = CCSprite::create("guard-calm.png"_spr);
        m_angry = CCSprite::create("guard-angry.png"_spr);
        m_solid = CCDrawNode::create();
        m_glow = CCDrawNode::create();
        m_angel = CCSprite::create("guard-angel.png"_spr);
        m_rays = CCSprite::create("angel-rays.png"_spr);
        m_bubble = SpeechBubble::create();
        if (!m_calm || !m_angry || !m_angel || !m_rays || !m_bubble || !m_solid || !m_glow) return false;

        for (auto sprite : { m_calm, m_angry }) {
            sprite->setAnchorPoint({ 1.f, 0.f });
            this->addChild(sprite);
        }
        m_angel->setAnchorPoint({ 0.5f, 0.f });
        this->addChild(m_angel);
        // Only adds light. How the texture is stored decides about the first value.
        m_rays->setBlendFunc({ m_rays->getBlendFunc().src, GL_ONE });
        this->addChild(m_rays, -1);
        this->addChild(m_bubble, 1);

        m_glow->setBlendFunc({ GL_ONE, GL_ONE });
        this->addChild(m_solid, 2);
        this->addChild(m_glow, 3);

        for (auto sound : { guard::Sound::Charge, guard::Sound::Laser, guard::Sound::Explosion, guard::Sound::Rampage }) {
            FMODAudioEngine::sharedEngine()->preloadEffect(soundFile(sound));
        }
        if (s_celebrate && s_celebrateSound) FMODAudioEngine::sharedEngine()->preloadEffect(celebrationFile());

        this->setVisible(s_enabled);
        this->updateLayout();
        this->scheduleUpdate();
        return true;
    }

    void setMood(Mood mood) {
        m_mood = mood;
        m_moodTime = 0.f;
        // The angel stands in front of the level complete screen.
        int const order = mood == Mood::Angel ? Z_ORDER_WIN : Z_ORDER;
        if (this->getZOrder() != order) m_layer->reorderChild(this, order);
        this->updateLayout();
    }

    void talk(guard::Lines lines, float seconds) {
        m_bubble->say(m_lines.pick(lines, random::nextU64()), seconds, 120.f);
        m_untilTalk = random::generate(14.f, 28.f);
        this->updateLayout();
    }

    void talkWhilePlaying(float dt) {
        if (!this->canTalk() || !s_speechIdle || s_onlyOnDeath) return;
        if (m_mood != Mood::Calm || m_bubble->isTalking()) return;
        m_untilTalk -= dt;
        if (m_untilTalk > 0.f) return;
        if (std::exchange(m_greeted, true)) this->talk(guard::lines::IDLE, 3.2f);
        else this->talk(guard::lines::GREETING, 3.2f);
    }

    // Platformer levels have no percentage.
    float getPercent() const { return m_layer->m_isPlatformer ? 50.f : m_layer->getCurrentPercent(); }

    void talkAfterDeath(float percent, bool rampage) {
        if (!this->canTalk()) return;
        if (rampage) return this->talk(guard::lines::RAMPAGE, 4.5f);
        // Lines about the start and the end of a level are mixed with the usual ones.
        bool const special = random::chance(0.6);
        if (special && percent < 5.f) this->talk(guard::lines::DEATH_EARLY, 2.8f);
        else if (special && percent >= 85.f) this->talk(guard::lines::DEATH_LATE, 2.8f);
        else this->talk(guard::lines::DEATH, 2.8f);
    }

    void updateLayout() {
        auto const winSize = CCDirector::get()->getWinSize();
        float right = winSize.width;
        if (s_insideCrop) {
            right = std::min(right, (winSize.width + winSize.height * 16.f / 9.f) / 2.f);
        }
        m_calm->setVisible(m_mood == Mood::Calm && !s_onlyOnDeath);
        m_angry->setVisible(m_mood == Mood::Angry);
        m_angel->setVisible(m_mood == Mood::Angel);
        m_rays->setVisible(m_mood == Mood::Angel);

        // He trembles while his eyes are firing.
        float const tremble = m_show.getShake() * 1.6f;
        CCPoint const pos {
            right + random::generate(-1.f, 1.f) * tremble,
            std::min(0.f, random::generate(-1.f, 1.f) * tremble),
        };
        for (auto sprite : { m_calm, m_angry }) {
            sprite->setScale(BASE_SCALE * s_size);
            sprite->setPosition(pos);
        }
        auto const size = m_angry->getScaledContentSize();
        for (int i = 0; i < 2; i++) {
            m_eyes[i] = { pos.x - size.width * (1.f - EYES_X[i]), pos.y + size.height * EYES_Y };
        }

        if (m_mood == Mood::Angel) {
            this->updateAngel(right);
        }
        else {
            m_bubble->setPosition({ right - size.width * (1.f - MOUTH_X), size.height * MOUTH_Y });
            m_bubble->place(std::max(0.f, MARGIN + m_bubble->getSize().height / 2.f - m_bubble->getPositionY()));
        }
    }

    void updateAngel(float right) {
        // Pops in with a little bounce, then floats gently.
        float const t = std::min(1.f, m_moodTime / 0.45f) - 1.f;
        float const pop = std::max(0.01f, 1.f + 2.7f * t * t * t + 1.7f * t * t);
        float const scale = BASE_SCALE * s_size;
        auto const size = m_angel->getContentSize() * scale;
        // The picture ends at his chest, so its lower edge must never come into view.
        CCPoint const pos { right - size.width / 2.f, (std::sin(m_moodTime * 1.8f) - 1.f) * 2.f * s_size };
        m_angel->setScale(scale * pop);
        m_angel->setPosition(pos);

        m_rays->setScale(scale * pop * (1.9f + 0.08f * std::sin(m_moodTime * 2.6f)));
        m_rays->setRotation(m_moodTime * 10.f);
        m_rays->setPosition({ pos.x, pos.y + size.height * HEAD_Y });

        auto const bubble = m_bubble->getSize();
        float const highest = CCDirector::get()->getWinSize().height - MARGIN - bubble.height - SpeechBubble::getReach();
        m_bubble->setPosition({ pos.x, std::min(pos.y + size.height * HALO_Y, highest) });
        m_bubble->place(std::min(0.f, right - MARGIN - bubble.width / 2.f - pos.x));
    }

    void redraw() {
        bool const visuals = m_show.hasVisuals();
        if (!visuals && !m_drawn) return;
        m_solid->clear();
        m_glow->clear();
        if (visuals) m_show.draw(*this, m_eyes, s_size);
        m_drawn = visuals;
    }

    guard::Vec toScreen(GameObject* object) {
        auto const parent = object->getParent();
        auto const world = parent
            ? parent->convertToWorldSpace(object->getPosition())
            : m_layer->m_objectLayer->convertToWorldSpace(object->getRealPosition());
        auto const pos = this->convertToNodeSpace(world);
        return { pos.x, pos.y };
    }

    guard::Target targetFor(GameObject* object) {
        auto const size = object->getScaledContentSize();
        float const zoom = m_layer->m_gameState.m_cameraZoom;
        float const radius = std::max(std::abs(size.width), std::abs(size.height)) / 2.f * zoom;
        auto const color = object->getColor();
        // Black pieces would be invisible on dark backgrounds.
        auto const channel = [](GLubyte value) { return std::max(0.25f, value / 255.f); };
        return {
            this->toScreen(object),
            std::clamp(radius, 7.f, 34.f),
            { channel(color.r), channel(color.g), channel(color.b) },
        };
    }

    // Picks what gets destroyed, from what is on the screen right now.
    void aim() {
        auto const player = this->toScreen(m_player);
        std::vector<guard::Target> targets;
        // Without an object he shoots where the player died.
        targets.push_back(m_killer ? this->targetFor(m_killer) : guard::Target { player, 14.f, { 1.f, 1.f, 1.f } });
        m_objects.assign(1, m_killer && !isProtected(m_killer) ? m_killer : nullptr);
        m_nearby.clear();
        m_unseen.clear();

        auto& first = targets[0];
        if (!s_onlyKiller) {
            this->findObjectsNearby();
            float const grid = guard::GRID * m_layer->m_gameState.m_cameraZoom;
            first.radius = std::max(first.radius, grid / 2.f);
            // The middle of a long object can be far away from where the player hit it.
            first.pos = guard::within(first.pos, player, grid);
        }
        auto const winSize = CCDirector::get()->getWinSize();
        first.pos.x = std::clamp(first.pos.x, 0.f, winSize.width);
        first.pos.y = std::clamp(first.pos.y, 0.f, winSize.height);

        if (m_rampage) this->addObjectsOnScreen(targets);
        if (s_stayDestroyed) this->findUnseenObstacles();

        // The camera also gets to its place at the end of the frame.
        m_shaken.clear();
        for (CCNode* node : { m_layer->m_objectLayer, m_layer->m_inShaderObjectLayer, m_layer->m_aboveShaderObjectLayer }) {
            if (node) m_shaken.push_back({ node, node->getPosition() });
        }

        auto const pace = guard::Pace::of(s_respawnTime, m_rampage);
        m_show.start(std::move(targets), m_rampage, static_cast<uint32_t>(random::nextU64()), pace.speed);
        m_untilRespawn = m_show.getDuration() + pace.rest;
        m_explosionAge = EXPLOSION_LENGTH;
    }

    // Whether the level plays differently without an object: portals, speed changes, orbs, pads,
    // coins, keys, checkpoints and so on. The game reacts to touching any type but these.
    static bool isVital(GameObject* object) {
        // To the game, the exits of teleport portals are only decoration.
        if (object->m_objectID == 749 || object->m_objectID == 2064) return true;
        switch (object->m_objectType) {
            case GameObjectType::Solid:
            case GameObjectType::Slope:
            case GameObjectType::Breakable:
            case GameObjectType::Hazard:
            case GameObjectType::AnimatedHazard:
            case GameObjectType::Decoration: return false;
            default: return true;
        }
    }

    // Without its vital objects a level could not be beaten anymore, so they are only destroyed
    // when they come back in the next attempt.
    static bool isProtected(GameObject* object) { return s_stayDestroyed && isVital(object); }

    // Whether an object is on the screen and can be hidden. The end wall moves when it is shown
    // again, so it has to stay.
    bool canDestroy(GameObject* object) const {
        return object && object != m_killer && object != m_layer->m_endPortal && object != m_layer->m_anticheatSpike
            && object->m_isActivated && object->isVisible() && object->getParent() && !isProtected(object);
    }

    // Finds everything that touches the player or is within one grid square of them. Decoration
    // counts too, and moved objects count where they are now.
    void findObjectsNearby() {
        auto const parent = m_player->getParent();
        if (!parent) return;
        auto const world = parent->convertToWorldSpace(m_player->getPosition());
        guard::Vec const center { world.x, world.y };
        auto const level = m_layer->m_objectLayer->nodeToWorldTransform();
        float const radius = guard::GRID * std::hypot(level.a, level.b);

        auto const asSprite = [](CCNode* node) { return typeinfo_cast<CCSprite*>(node); };
        for (auto object : CCArrayExt<GameObject*>(m_layer->m_objects)) {
            // Objects that belong to the interface are not at a place in the level.
            if (!this->canDestroy(object) || object->m_isUIObject) continue;
            // Particles have no shape, so for them it depends on where the object is.
            auto const pos = object->getParent()->convertToWorldSpace(object->getPosition());
            if (std::hypot(pos.x - center.x, pos.y - center.y) <= radius
                || guard::touches(object, center, radius, asSprite)
                || (object->m_colorSprite && guard::touches(object->m_colorSprite, center, radius, asSprite))) {
                m_nearby.push_back(object);
            }
        }
    }

    static bool isObstacle(GameObject* object) {
        switch (object->m_objectType) {
            case GameObjectType::Solid:
            case GameObjectType::Slope:
            case GameObjectType::Breakable:
            case GameObjectType::Hazard:
            case GameObjectType::AnimatedHazard: return !object->m_isNoTouch;
            default: return false;
        }
    }

    // Many levels are decoration with invisible blocks and spikes inside. When destroyed objects
    // don't come back, those have to go too, or the next attempt would hit something that nobody
    // can see. Other invisible objects like triggers and portals stay, the level needs them.
    void findUnseenObstacles() {
        auto const parent = m_player->getParent();
        if (!parent) return;
        auto const level = m_layer->m_objectLayer;
        auto const player = level->convertToNodeSpace(parent->convertToWorldSpace(m_player->getPosition()));
        auto const winSize = CCDirector::get()->getWinSize();

        for (auto object : CCArrayExt<GameObject*>(m_layer->m_objects)) {
            if (!object || object == m_killer) continue;
            if (object == m_layer->m_endPortal || object == m_layer->m_anticheatSpike) continue;
            if (!object->m_isActivated || object->m_isGroupDisabled || object->m_isUIObject) continue;
            if (!isObstacle(object) || !(object->m_isInvisible || object->getOpacity() < 10)) continue;

            CCRect const box = object->getObjectRect();
            CCPoint const middle { box.getMidX(), box.getMidY() };
            // For quarter turns the game has already swapped the sides.
            float const rotation = object->m_isRotationAligned ? 0.f : object->getObjectRotation();
            bool hit = !s_onlyKiller && guard::touchesBox(
                { middle.x, middle.y }, box.size.width, box.size.height, rotation, { player.x, player.y }, guard::GRID
            );
            if (!hit && m_rampage) {
                auto const pos = this->convertToNodeSpace(level->convertToWorldSpace(middle));
                hit = pos.x >= 0.f && pos.x <= winSize.width && pos.y >= 0.f && pos.y <= winSize.height;
            }
            if (hit) m_unseen.push_back(object);
        }
    }

    void destroyObject(GameObject* object) {
        if (!object) return;
        m_destroyed.push_back(object);
        if (!object->isVisible()) return;
        object->setVisible(false);
        m_hidden.push_back(object);
    }

    void addObjectsOnScreen(std::vector<guard::Target>& targets) {
        auto const winSize = CCDirector::get()->getWinSize();
        for (auto object : CCArrayExt<GameObject*>(m_layer->m_objects)) {
            if (!this->canDestroy(object) || object->m_isHide || object->getOpacity() < 10) continue;
            if (std::ranges::find(m_nearby, object) != m_nearby.end()) continue;

            auto const target = this->targetFor(object);
            if (target.pos.x < 0.f || target.pos.x > winSize.width) continue;
            if (target.pos.y < 0.f || target.pos.y > winSize.height) continue;

            m_objects.push_back(object);
            targets.push_back(target);
        }
    }

    void restoreObjects() {
        for (auto object : m_hidden) {
            // Objects that left the screen in the meantime have to stay hidden.
            if (object->m_isActivated) object->setVisible(true);
        }
        m_hidden.clear();
    }

    // Undoes what keepObjectsHidden() does to objects that stay destroyed.
    void bringBack() {
        for (auto object : m_gone) {
            object->m_isDisabled = false;
            object->m_isDisabled2 = false;
            if (object->m_isActivated && !object->m_isInvisible) object->setVisible(true);
        }
        m_gone.clear();
    }

    // Finds everything in a node that moves on its own, like particles.
    static void collectNodes(CCNode* node, std::vector<Ref<CCNode>>& nodes) {
        // Something from another mod, whose node IDs start with the mod's ID and a slash.
        if (std::string_view(node->getID()).contains('/')) return;
        if (!CCDirector::get()->getScheduler()->isTargetPaused(node)) nodes.push_back(node);
        for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
            if (child) collectNodes(child, nodes);
        }
    }

    static void resumeNodes(std::vector<Ref<CCNode>>& nodes) {
        // While the pause menu is open nothing is running. The game resumes it all by itself.
        for (auto& node : nodes) {
            if (node->isRunning()) node->resumeSchedulerAndActions();
        }
        nodes.clear();
    }

    // Only stops what belongs to the level. Buttons, menus and other mods go on as usual. The game's
    // own update is skipped in GuardGameLayer.
    void pauseLevel() {
        m_paused.clear();
        for (CCNode* node : { m_layer->m_objectLayer, m_layer->m_inShaderObjectLayer, m_layer->m_aboveShaderObjectLayer }) {
            if (node) collectNodes(node, m_paused);
        }
        for (auto& node : m_paused) node->pauseSchedulerAndActions();
    }

    // Stops the game's texts and its timers for respawning and for the retry menu.
    void pauseTimers() {
        m_pausedPopups.clear();
        for (auto& node : m_popups) collectNodes(node, m_pausedPopups);
        for (auto& node : m_pausedPopups) node->pauseSchedulerAndActions();
        m_layer->getActionManager()->pauseTarget(m_layer);
    }

    void resumeTimers() {
        if (!std::exchange(m_firing, false)) return;
        resumeNodes(m_pausedPopups);
        m_popups.clear();
        if (m_layer->isRunning()) m_layer->getActionManager()->resumeTarget(m_layer);
    }

    void freeze() {
        if (m_frozen) return;
        m_frozen = m_firing = true;
        s_frozenLayer = m_layer;
        this->pauseLevel();
        this->pauseTimers();

        // "Disable explosion shake" in the game's own options.
        m_shakeAllowed = !GameManager::sharedState()->getGameVariable("0014");
    }

    void shakeLevel() {
        if (!m_frozen || !m_shakeAllowed) return;
        float const amount = m_show.getShake() * 3.5f;
        CCPoint const offset { random::generate(-1.f, 1.f) * amount, random::generate(-1.f, 1.f) * amount };
        for (auto const& [node, pos] : m_shaken) node->setPosition(pos + offset);
    }

    void endFreeze() {
        if (!m_frozen) return;
        m_frozen = false;
        s_frozenLayer = nullptr;

        for (auto const& [node, pos] : m_shaken) node->setPosition(pos);
        m_shaken.clear();
        m_player->setOpacity(m_opacityAfterDeath);
        resumeNodes(m_paused);
        this->resumeTimers();
    }

    // The lasers are done. The level stays on the same frame until the next attempt, only the game's
    // texts and timers go on.
    void finish() {
        this->resumeTimers();
        // Without auto-retry the game shows its menu instead, and after some rewards it waits
        // for a dialog to be closed. Then there is no such action and the game goes on by itself.
        m_respawnWaiting = m_layer->getActionByTag(RESPAWN_TAG) != nullptr;
    }

    void respawn() {
        m_respawnWaiting = false;
        // Otherwise it could end the next attempt's death too early.
        m_layer->stopActionByTag(RESPAWN_TAG);
        m_layer->delayedResetLevel();
        // The new attempt has already ended this. But if another mod skipped the respawn, the level
        // must not stand still forever.
        this->endFreeze();

        // The game stops all sounds when it respawns. A quick respawn must not cut off the
        // explosion, so it goes on where it was.
        float const heard = m_explosionAge * m_explosionSpeed;
        if (heard >= EXPLOSION_LENGTH || s_volume <= 0.f) return;
        auto engine = FMODAudioEngine::sharedEngine();
        int const id = engine->playEffect(soundFile(guard::Sound::Explosion), m_explosionSpeed, 0.f, m_explosionVolume);
        if (auto channel = engine->channelForChannelID(id)) {
            channel->setPosition(static_cast<unsigned>(heard * 1000.f), FMOD_TIMEUNIT_MS);
        }
        m_explosionAge = EXPLOSION_LENGTH;
    }
};

// Cheat API counts the active cheats separately for every list, so each report has to be taken back
// exactly once. Its functions for all lists at once have no effect (they change a copy), so this
// goes through them one by one. Does nothing if the player doesn't have Cheat API.
static void reportToCheatAPI(bool cheating) {
    for (auto list : { "ROBTOP", "DEMONLIST", "GDDL", "AREDL", "PEMONLIST", "MODMAKEROPINION" }) {
        if (cheating) cheatAPIEvents::setCheatingOne(list);
        else cheatAPIEvents::endCheatingOne(list);
    }
}

// The children of a node that are not in `before`.
static std::vector<Ref<CCNode>> newChildren(CCNode* parent, std::unordered_set<CCNode*> const& before) {
    std::vector<Ref<CCNode>> nodes;
    for (auto node : CCArrayExt<CCNode*>(parent->getChildren())) {
        if (!before.contains(node)) nodes.push_back(node);
    }
    return nodes;
}

class $modify(GuardPlayLayer, PlayLayer) {
    struct Fields {
        GuardNode* m_guard = nullptr;
        // Whether Testmode is on because of this mod.
        bool m_testMode = false;
        // Whether this attempt is missing objects because of "Objects Stay Destroyed". That is a
        // cheat, so it is reported for as long as this is true.
        bool m_cheating = false;

        ~Fields() {
            if (m_cheating) reportToCheatAPI(false);
        }
    };

    // Both run late, which means right around the game's own code. Everything that is added to the
    // level in between is then part of the game's death effect, and another mod's safe mode can't
    // turn off Testmode before the game looks at it.
    static void onModify(auto& self) {
        (void)self.setHookPriorityPre("PlayLayer::destroyPlayer", Priority::VeryLate);
        (void)self.setHookPriorityPre("PlayLayer::levelComplete", Priority::VeryLate);
    }

    // A level with missing objects is easier, so it is treated like one with a start position:
    // the game says "Testmode" and saves no progress.
    void startTestMode() {
        auto guard = m_fields->m_guard;
        if (!guard || !guard->isMissingObjects() || m_isTestMode) return;
        m_fields->m_testMode = true;
        m_isTestMode = true;
    }

    void updateCheating() {
        auto guard = m_fields->m_guard;
        bool const cheating = guard && guard->isMissingObjects();
        if (std::exchange(m_fields->m_cheating, cheating) != cheating) reportToCheatAPI(cheating);
    }

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        if (auto node = GuardNode::create(this)) {
            this->addChild(node, Z_ORDER);
            m_fields->m_guard = node;
        }
        else {
            log::error("Unable to create the guard");
        }
        return true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        this->startTestMode();
        auto guard = m_fields->m_guard;
        bool const wasDead = m_playerDied;
        if (!guard || !guard->isActive() || wasDead) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }
        if (m_isPracticeMode || !s_lasers) {
            PlayLayer::destroyPlayer(player, object);
            if (m_playerDied) guard->onDeathWithoutLasers();
            return;
        }

        auto const target = player ? player : m_player1;
        GLubyte const opacity = target->getOpacity();
        std::unordered_set<CCNode*> before;
        for (auto node : CCArrayExt<CCNode*>(m_objectLayer->getChildren())) before.insert(node);
        for (auto node : CCArrayExt<CCNode*>(this->getChildren())) before.insert(node);

        PlayLayer::destroyPlayer(player, object);

        // The game calls this function without killing the player too, and noclip blocks it.
        if (!m_playerDied) return;

        auto effects = newChildren(m_objectLayer, before);
        std::erase_if(effects, [](auto& node) { return !node->isVisible(); });
        guard->onDeath(target, object, opacity, effects, newChildren(this, before));
    }

    // The game's respawn timer calls this. While the lasers are busy, the guard decides when to
    // respawn and calls it himself, so this is the one place where the original can be skipped.
    void delayedResetLevel() {
        auto guard = m_fields->m_guard;
        if (guard && guard->isHoldingRespawn()) return;
        PlayLayer::delayedResetLevel();
    }

    void resetLevel() {
        auto guard = m_fields->m_guard;
        if (guard) guard->onReset();
        // Back to what the game itself would use.
        if (std::exchange(m_fields->m_testMode, false)) m_isTestMode = m_startPosObject != nullptr;
        PlayLayer::resetLevel();
        this->updateCheating();
        if (!guard || !guard->isMissingObjects()) return;
        guard->keepObjectsHidden();
        this->startTestMode();
        this->updateTestModeLabel();
    }

    void levelComplete() {
        this->startTestMode();
        PlayLayer::levelComplete();
        // Practice mode does not count as beating the level.
        auto guard = m_fields->m_guard;
        if (guard && s_enabled && s_celebrate && !m_isPracticeMode) guard->onWin();
    }

    void resume() {
        PlayLayer::resume();
        auto guard = m_fields->m_guard;
        if (guard && guard->isFrozen()) guard->freezeAgain();
    }

    void updateVisibility(float dt) {
        PlayLayer::updateVisibility(dt);
        if (auto guard = m_fields->m_guard) guard->keepObjectsHidden();
    }
};

class $modify(GuardGameLayer, GJBaseGameLayer) {
    // Right around the game's own code, so that only the game stands still. The hooks of other mods
    // run as usual.
    static void onModify(auto& self) {
        (void)self.setHookPriorityPre("GJBaseGameLayer::update", Priority::VeryLate);
    }

    // Not calling the original is the point: the level must not move until the next attempt.
    void update(float dt) {
        if (s_frozenLayer == this) return;
        GJBaseGameLayer::update(dt);
    }
};

// Eclipse asks this again on every frame. Does nothing if the player doesn't have Eclipse.
$on_game(Loaded) {
    eclipse::modules::registerCheat("Evil GothamChess: Objects Stay Destroyed", [] {
        auto layer = PlayLayer::get();
        return layer && static_cast<GuardPlayLayer*>(layer)->m_fields->m_cheating;
    });
}
