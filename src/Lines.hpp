#pragma once

// Everything he says. Add, change or remove lines here.
// Contains no game code, so it can be checked outside of Geometry Dash.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace guard {

using Lines = std::span<char const* const>;

namespace lines {
    // When a level is opened. This is still the friendly coach.
    inline constexpr char const* GREETING[] = {
        "Good luck! Have fun! Do NOT blunder.",
        "Welcome back! I have been waiting.",
        "Hi! I'm your friendly coach. :)",
        "New game! Let's play some good moves.",
    };

    // Every now and then while playing.
    inline constexpr char const* IDLE[] = {
        "You've got this! Probably.",
        "Best move here? Jump.",
        "Nice tempo. Keep developing.",
        "Control the center. Of the screen.",
        "Don't look at me. Look at the level.",
        "Think first. Then click.",
        "I believe in you. For now.",
        "Please do not stalemate.",
        "Castle early. Jump late.",
        "I like your cube. Keep it safe.",
        "I'm not mad. Not yet.",
        "Solid. Boring, but solid.",
        "Smile! I am always watching. :)",
        "That was theory. I think.",
    };

    // After a death.
    inline constexpr char const* DEATH[] = {
        "BLUNDER.",
        "That spike was FREE and it took YOU.",
        "You hung your cube in ONE move.",
        "I saw that. I see everything.",
        "WHY would you play that?!",
        "Homework: this jump. One hundred times.",
        "Even Mittens would have jumped.",
        "The engine said jump. You said no.",
        "Sit down. We are reviewing this game.",
        "You are playing against ME now.",
        "Your rating went down. Again.",
        "I taught you better than this.",
        "Resign? No. You will play on.",
        "Brilliant move by the spike.",
        "There was a mate in one. You missed it.",
        "Your click was an inaccuracy. Mine isn't.",
        "Opponent eliminated. You're welcome.",
        "My eyes were getting warm anyway.",
        "Is this a gambit? Tell me it's a gambit.",
        "That is not in the opening book.",
    };

    // After a death in the first few percent.
    inline constexpr char const* DEATH_EARLY[] = {
        "You lost in the OPENING.",
        "Move one. You blundered on MOVE ONE.",
        "The game just STARTED!",
        "Scholar's mate. By a spike.",
    };

    // After a death close to the end.
    inline constexpr char const* DEATH_LATE[] = {
        "You were WINNING! YOU WERE WINNING!",
        "Completely winning. Completely THROWN.",
        "You just STALEMATED the level.",
        "One move from mate. ONE.",
        "I was about to be proud of you.",
    };

    // When he destroys everything.
    inline constexpr char const* RAMPAGE[] = {
        "ENOUGH! I SACRIFICE... EVERYTHING!",
        "CLEAR. THE. BOARD.",
        "NOBODY GETS A REMATCH!",
        "IF YOU CAN'T WIN, NOTHING CAN!",
        "NO MORE PIECES. NO MORE PROBLEMS.",
    };

    // At the top of the settings page.
    inline constexpr char const* SETTINGS[] = {
        "Choose your settings. Do NOT blunder them.",
        "Every setting is a move. Think first.",
        "You want to turn me OFF? Interesting.",
        "I suggest more volume. And more lasers.",
    };
}

// Picks random lines without saying the same thing twice in a row.
class LinePicker {
public:
    char const* pick(Lines from, uint64_t random) {
        auto const last = m_last.find(from.data());
        size_t index;
        if (last == m_last.end() || from.size() < 2) {
            index = random % from.size();
        }
        else {
            index = random % (from.size() - 1);
            if (index >= last->second) index++;
        }
        m_last[from.data()] = index;
        return from[index];
    }

private:
    std::unordered_map<void const*, size_t> m_last;
};

// A piece of a speech that is said at a certain time.
struct SpeechPart {
    std::string text;
    float start = 0.f;
    float duration = 0.f;
};

// The level's name in capital letters.
inline std::string shoutedName(std::string_view name) {
    auto const first = name.find_first_not_of(' ');
    if (first == std::string_view::npos) return "THE LEVEL";
    std::string text(name.substr(first, name.find_last_not_of(' ') - first + 1));
    for (auto& c : text) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return text;
}

// Timed to the loud parts of celebration.wav (seconds).
inline std::vector<SpeechPart> winSpeech(std::string_view levelName) {
    return {
        { "My Son! ", 2.45f, 0.6f },
        { "You have FINALLY WON. ", 3.5f, 1.4f },
        { "Thank you for not stalemating. ", 5.6f, 1.7f },
        { "YOU'VE FINALLY BEATEN " + shoutedName(levelName) + "!", 7.75f, 1.8f },
    };
}

inline std::string fullText(std::vector<SpeechPart> const& parts) {
    std::string text;
    for (auto const& part : parts) text += part.text;
    return text;
}

// How much of the whole text has been said after `time` seconds, from 0 to 1.
inline float spokenShare(std::vector<SpeechPart> const& parts, float time) {
    float said = 0.f;
    float total = 0.f;
    for (auto const& part : parts) {
        float const length = static_cast<float>(part.text.size());
        total += length;
        float const progress = part.duration > 0.f ? (time - part.start) / part.duration : (time >= part.start ? 1.f : 0.f);
        said += length * std::clamp(progress, 0.f, 1.f);
    }
    return total > 0.f ? said / total : 1.f;
}

}
