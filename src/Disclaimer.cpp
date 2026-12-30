#include <Geode/Geode.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/ui/GeodeUI.hpp>

using namespace geode::prelude;

namespace {
    constexpr auto SEEN_KEY = "seen-ai-disclaimer";

    constexpr auto TEXT =
        "<cy>This mod was made with AI.</c> <cj>Claude</c> (by Anthropic) wrote the code and made the angel, "
        "the laser sounds and most of his lines, based on the ideas of <cg>KSol72</c>. The voice when you "
        "win is an <cy>AI imitation</c> from a meme, not the real GothamChess.\n\n"
        "It is a <cr>fan-made parody</c>, not made or endorsed by GothamChess, Chess.com or RobTop.";
}

// Tells everyone once, on the first main menu after installing, that AI was used.
$on_game(Loaded) {
    if (Mod::get()->getSavedValue<bool>(SEEN_KEY)) return;

    createQuickPopup("AI Disclaimer", TEXT, "Got it!", "Settings", 380.f, [](FLAlertLayer*, bool settings) {
        Mod::get()->setSavedValue(SEEN_KEY, true);
        if (auto result = Mod::get()->saveData(); result.isErr()) {
            log::warn("Unable to remember that the disclaimer was read: {}", result.unwrapErr());
        }
        if (settings) openSettingsPopup(Mod::get());
    });
}
