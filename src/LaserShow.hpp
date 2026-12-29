#pragma once

// The laser sequence: timing, beams, explosions and sparks.
// Contains no game code, so it can be run and checked outside of Geometry Dash.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace guard {

struct Vec {
    float x = 0.f;
    float y = 0.f;
};

struct Color {
    float r = 1.f;
    float g = 1.f;
    float b = 1.f;
};

struct Target {
    Vec pos;
    float radius = 15.f;
    Color color;
};

enum class Sound { Charge, Laser, Explosion, Rampage };

// Receives what happens during the sequence.
class Events {
public:
    virtual void onDestroyed(size_t target) = 0;
    virtual void onSound(Sound sound, float speed, float volume) = 0;

protected:
    ~Events() = default;
};

// Draws the sequence. `glow` shapes brighten what is behind them.
class Canvas {
public:
    virtual void dot(Vec pos, float radius, Color color, float alpha, bool glow) = 0;
    virtual void line(Vec from, Vec to, float radius, Color color, float alpha, bool glow) = 0;

protected:
    ~Canvas() = default;
};

class LaserShow {
public:
    // Timeline in seconds at normal speed, counted from the moment of death.
    static constexpr float FIRE_AT = 0.7f;
    static constexpr float CHARGE_AT = 0.15f;
    static constexpr float NORMAL_END = 1.35f;
    static constexpr float ROAR_AT = 1.2f;
    static constexpr float RAMPAGE_AT = 1.65f;
    static constexpr float RAMPAGE_MIN = 0.8f;
    static constexpr float RAMPAGE_MAX = 7.2f;
    static constexpr float RAMPAGE_REST = 0.5f;

    static constexpr size_t MAX_BEAMS = 24;
    static constexpr size_t MAX_BLASTS = 48;
    static constexpr size_t MAX_SPARKS = 600;

    // The first target is what the player died to. The rest is only used in a rampage.
    void start(std::vector<Target> targets, bool rampage, uint32_t seed, float speed = 1.f) {
        this->clear();
        m_speed = speed;
        m_random = seed | 1u;
        m_targets = std::move(targets);
        m_rampage = rampage && m_targets.size() > 1;
        m_playing = !m_targets.empty();

        m_order.clear();
        if (!m_rampage) return;

        for (size_t i = 1; i < m_targets.size(); i++) m_order.push_back(i);
        for (size_t i = m_order.size(); i > 1; i--) {
            std::swap(m_order[i - 1], m_order[this->randomInt(i)]);
        }
        float const count = static_cast<float>(m_order.size());
        m_rampageLength = std::clamp(count * 0.05f, RAMPAGE_MIN, RAMPAGE_MAX);
        // Fewer sparks per explosion when there are a lot of explosions.
        m_sparksPerBlast = std::clamp(static_cast<int>(900.f * m_rampageLength / count), 4, 18);
    }

    void clear() {
        m_playing = m_rampage = m_firedFirst = m_playedCharge = m_playedRoar = false;
        m_time = m_shake = m_eyeGlow = m_laserQuiet = m_blastQuiet = 0.f;
        m_nextShot = 0;
        m_targets.clear();
        m_order.clear();
        m_beams.clear();
        m_blasts.clear();
        m_sparks.clear();
    }

    // The game should stay frozen while this is true.
    bool isPlaying() const { return m_playing; }
    // Sparks can still be flying after the game continues.
    bool hasVisuals() const {
        return m_eyeGlow > 0.f || !m_beams.empty() || !m_blasts.empty() || !m_sparks.empty();
    }
    float getShake() const { return m_shake; }
    float getTime() const { return m_time; }
    float getEndTime() const {
        return m_rampage ? RAMPAGE_AT + m_rampageLength + RAMPAGE_REST : NORMAL_END;
    }
    float getSpeed() const { return m_speed; }
    // How long the sequence really takes at its speed.
    float getDuration() const { return this->getEndTime() / m_speed; }

    size_t beamCount() const { return m_beams.size(); }
    size_t blastCount() const { return m_blasts.size(); }
    size_t sparkCount() const { return m_sparks.size(); }

    void update(float dt, Events& events) {
        // Sounds keep their distance at any speed.
        m_laserQuiet -= dt;
        m_blastQuiet -= dt;
        dt *= m_speed;
        m_shake *= std::exp(-7.f * dt);
        if (m_shake < 0.01f) m_shake = 0.f;

        if (m_playing) {
            m_time += dt;
            this->advance(events);
        }
        else {
            m_eyeGlow = std::max(0.f, m_eyeGlow - dt * 4.f);
        }
        this->updateBeams(dt, events);
        this->updateParticles(dt);

        if (m_playing && m_time >= this->getEndTime()) {
            // Nothing may be left standing, even after a long lag spike.
            for (auto& beam : m_beams) this->explode(beam, events);
            m_playing = false;
        }
    }

    void draw(Canvas& canvas, Vec const (&eyes)[2], float scale) const {
        Color const red { 1.f, 0.08f, 0.05f };
        Color const hot { 1.f, 0.86f, 0.78f };

        for (auto const& blast : m_blasts) {
            float const t = blast.age / blast.life;
            float const size = blast.radius * (0.7f + 1.9f * std::sqrt(t));
            canvas.dot(blast.pos, size, { 1.f, 0.38f, 0.08f }, 0.42f * (1.f - t), true);
            canvas.dot(blast.pos, size * 0.62f, { 1.f, 0.6f, 0.15f }, 0.85f * (1.f - t), false);
            if (t < 0.45f) {
                canvas.dot(blast.pos, blast.radius * (0.55f + t), { 1.f, 0.97f, 0.85f }, 1.f - t / 0.45f, false);
            }
        }
        for (auto const& spark : m_sparks) {
            float const left = 1.f - spark.age / spark.life;
            Vec const tail { spark.pos.x - spark.vel.x * 0.035f, spark.pos.y - spark.vel.y * 0.035f };
            canvas.line(tail, spark.pos, spark.width * (0.35f + 0.65f * left), spark.color, std::min(1.f, left * 2.f), false);
        }
        for (auto const& beam : m_beams) {
            float const reach = std::min(1.f, beam.age / beam.travel);
            float const fade = std::min(1.f, (beam.life - beam.age) / (beam.life * 0.4f));
            float const flicker = 0.85f + 0.15f * std::sin(m_time * 95.f + beam.target.pos.x);
            float const width = beam.width * scale * flicker * fade;
            for (auto const& eye : eyes) {
                Vec const tip {
                    eye.x + (beam.target.pos.x - eye.x) * reach,
                    eye.y + (beam.target.pos.y - eye.y) * reach,
                };
                canvas.line(eye, tip, width * 2.4f, red, 0.28f * fade, true);
                canvas.line(eye, tip, width, red, 0.95f * fade, false);
                canvas.line(eye, tip, width * 0.4f, hot, fade, false);
                canvas.dot(tip, width * 2.6f, { 1.f, 0.5f, 0.3f }, 0.6f * fade, true);
            }
        }
        if (m_eyeGlow > 0.f) {
            float const pulse = m_eyeGlow * (0.88f + 0.12f * std::sin(m_time * 60.f));
            for (auto const& eye : eyes) {
                canvas.dot(eye, 13.f * scale * pulse, red, 0.22f * pulse, true);
                canvas.dot(eye, 7.f * scale * pulse, red, 0.5f * pulse, true);
                canvas.dot(eye, 3.4f * scale * pulse, red, 0.95f * pulse, false);
                canvas.dot(eye, 1.7f * scale * pulse, hot, pulse, false);
            }
        }
    }

private:
    struct Beam {
        Target target;
        size_t index = 0;
        float age = 0.f;
        float travel = 0.05f; // time until the beam reaches the target
        float burst = 0.05f;  // time until the target explodes
        float life = 0.2f;
        float width = 2.f;
        int sparks = 10;
        bool exploded = false;
    };
    struct Blast {
        Vec pos;
        float radius = 10.f;
        float age = 0.f;
        float life = 0.3f;
    };
    struct Spark {
        Vec pos;
        Vec vel;
        Color color;
        float width = 1.f;
        float age = 0.f;
        float life = 0.5f;
    };

    std::vector<Target> m_targets;
    std::vector<size_t> m_order;
    std::vector<Beam> m_beams;
    std::vector<Blast> m_blasts;
    std::vector<Spark> m_sparks;
    size_t m_nextShot = 0;
    uint32_t m_random = 1;
    int m_sparksPerBlast = 10;
    float m_rampageLength = 0.f;
    float m_speed = 1.f;
    float m_time = 0.f;
    float m_shake = 0.f;
    float m_eyeGlow = 0.f;
    float m_laserQuiet = 0.f;
    float m_blastQuiet = 0.f;
    bool m_playing = false;
    bool m_rampage = false;
    bool m_firedFirst = false;
    bool m_playedCharge = false;
    bool m_playedRoar = false;

    uint32_t nextRandom() {
        m_random ^= m_random << 13;
        m_random ^= m_random >> 17;
        m_random ^= m_random << 5;
        return m_random;
    }
    size_t randomInt(size_t end) { return this->nextRandom() % end; }
    float randomFloat(float min, float max) {
        return min + (max - min) * static_cast<float>(this->nextRandom() % 10000) / 9999.f;
    }

    void advance(Events& events) {
        if (!m_playedCharge && m_time >= CHARGE_AT) {
            m_playedCharge = true;
            events.onSound(Sound::Charge, 1.f, 0.6f);
        }
        float const charge = std::clamp((m_time - CHARGE_AT) / (FIRE_AT - CHARGE_AT), 0.f, 1.f);
        m_eyeGlow = charge * charge;

        if (!m_firedFirst && m_time >= FIRE_AT) {
            m_firedFirst = true;
            Beam beam;
            beam.target = m_targets[0];
            beam.travel = 0.06f;
            beam.burst = 0.16f;
            beam.life = 0.36f;
            beam.width = 2.6f;
            beam.sparks = 44;
            m_beams.push_back(beam);
            events.onSound(Sound::Laser, 0.9f, 0.8f);
        }

        if (!m_rampage) {
            if (m_firedFirst) m_eyeGlow = std::clamp((NORMAL_END - m_time) / 0.3f, 0.f, 1.f);
            return;
        }

        if (!m_playedRoar && m_time >= ROAR_AT) {
            m_playedRoar = true;
            events.onSound(Sound::Rampage, 1.f, 1.2f);
        }
        if (m_time < RAMPAGE_AT) return;

        // Starts slow and gets faster and faster.
        float const x = std::min(1.f, (m_time - RAMPAGE_AT) / m_rampageLength);
        size_t const due = x >= 1.f
            ? m_order.size()
            : static_cast<size_t>(static_cast<float>(m_order.size()) * (0.4f * x + 0.6f * x * x)) + 1;
        while (m_nextShot < std::min(due, m_order.size())) {
            Beam beam;
            beam.index = m_order[m_nextShot++];
            beam.target = m_targets[beam.index];
            beam.travel = 0.03f;
            beam.burst = 0.035f;
            beam.life = 0.13f;
            beam.width = 1.7f;
            beam.sparks = m_sparksPerBlast;
            m_beams.push_back(beam);
            if (m_laserQuiet <= 0.f) {
                m_laserQuiet = 0.065f;
                events.onSound(Sound::Laser, this->randomFloat(0.9f, 1.35f), 0.85f);
            }
        }
        // Too many to draw: the oldest ones finish early.
        if (m_beams.size() > MAX_BEAMS) {
            size_t const extra = m_beams.size() - MAX_BEAMS;
            for (size_t i = 0; i < extra; i++) this->explode(m_beams[i], events);
            m_beams.erase(m_beams.begin(), m_beams.begin() + static_cast<std::ptrdiff_t>(extra));
        }
    }

    void explode(Beam& beam, Events& events) {
        if (beam.exploded) return;
        beam.exploded = true;
        events.onDestroyed(beam.index);

        bool const first = beam.index == 0;
        m_shake = first ? 1.f : std::min(1.f, m_shake + 0.18f);

        if (m_blasts.size() >= MAX_BLASTS) m_blasts.erase(m_blasts.begin());
        m_blasts.push_back({ beam.target.pos, beam.target.radius * (first ? 1.5f : 1.f), 0.f, first ? 0.42f : 0.26f });

        for (int i = 0; i < beam.sparks && m_sparks.size() < MAX_SPARKS; i++) {
            float const angle = this->randomFloat(0.f, 6.2831853f);
            float const speed = this->randomFloat(60.f, first ? 330.f : 250.f);
            Spark spark;
            spark.pos = beam.target.pos;
            spark.vel = { std::cos(angle) * speed, std::sin(angle) * speed + 50.f };
            // Mix of fire and pieces in the object's own color.
            spark.color = i % 3 == 0 ? beam.target.color : Color { 1.f, this->randomFloat(0.35f, 0.9f), 0.12f };
            spark.width = this->randomFloat(0.8f, first ? 2.4f : 1.7f);
            spark.life = this->randomFloat(0.25f, first ? 0.8f : 0.5f);
            m_sparks.push_back(spark);
        }
        if (m_blastQuiet <= 0.f) {
            m_blastQuiet = 0.11f;
            events.onSound(Sound::Explosion, first ? 0.95f : this->randomFloat(0.85f, 1.3f), 0.95f);
        }
    }

    void updateBeams(float dt, Events& events) {
        for (auto& beam : m_beams) {
            beam.age += dt;
            if (beam.age >= beam.burst) this->explode(beam, events);
        }
        std::erase_if(m_beams, [](Beam const& beam) { return beam.age >= beam.life; });
    }

    void updateParticles(float dt) {
        for (auto& blast : m_blasts) blast.age += dt;
        std::erase_if(m_blasts, [](Blast const& blast) { return blast.age >= blast.life; });

        for (auto& spark : m_sparks) {
            spark.age += dt;
            spark.vel.y -= 420.f * dt;
            spark.pos.x += spark.vel.x * dt;
            spark.pos.y += spark.vel.y * dt;
        }
        std::erase_if(m_sparks, [](Spark const& spark) { return spark.age >= spark.life; });
    }
};

// Splits the time between dying and respawning into the lasers and the game's own death effect.
struct Pace {
    // With this the lasers run at normal speed and the game's own effect gets its usual second.
    static constexpr float NORMAL_TOTAL = LaserShow::NORMAL_END + 1.f;

    float speed = 1.f;
    float rest = 1.f;

    static Pace of(float total, bool rampage) {
        // Short times go mostly to the lasers, long ones become slow motion.
        float const lasers = std::min(0.8f * total, LaserShow::NORMAL_END * std::max(1.f, total / NORMAL_TOTAL));
        float const speed = LaserShow::NORMAL_END / lasers;
        // Slow motion would make a rampage take longer than 10 seconds.
        return { rampage ? std::max(1.f, speed) : speed, total - lasers };
    }
};

}
