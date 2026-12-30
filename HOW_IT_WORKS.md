# How Evil GothamChess works

This explains the code for someone who is new to C++. The code itself was written by an AI (Claude).

## The idea in one paragraph

A character sits in the bottom right corner while you play. When you die, the mod makes the level stand still, draws lasers from his eyes to whatever killed you, hides those objects with an explosion, and then lets the game respawn you. When you win, he turns into an angel. Nothing in the level is really deleted: destroyed objects are only made invisible until the next attempt.

## Words you need

- **Function**: a piece of code with a name, like `destroyPlayer`.
- **Hook**: Geode lets a mod put its own function in front of one of the game's functions. In the code, a hook looks like `class $modify(PlayLayer) { ... }`. Writing `PlayLayer::resetLevel();` inside it runs the original.
- **PlayLayer**: a level that is being played.
- **Node**: anything that can be on the screen. Nodes are inside other nodes.
- **Action**: something that happens to a node over time, like "wait one second, then respawn the player".
- **Testmode**: what the game itself uses when you play from a start position. It says "Testmode" on the screen and saves no progress.

## The files

| File | What it does |
|---|---|
| `src/main.cpp` | `GuardNode` (the character and everything that happens after a death or a win) and all hooks |
| `src/LaserShow.hpp` | The laser sequence: when what fires, explodes and makes a sound. No game code, only math and time |
| `src/Lines.hpp` | Everything he says, and picking a line without repeating the last one |
| `src/Touch.hpp` | Math: which objects touch the player |
| `src/SpeechBubble.hpp` | The speech bubble |
| `src/Banner.cpp` | The banner at the top of the settings page |
| `src/Disclaimer.cpp` | The message about AI and parody that is shown once after installing |
| `mod.json` | Name, version, settings, and which other mods this one can use |
| `.github/workflows/build.yml` | Builds the mod on GitHub |
| `.github/workflows/platforms.yml` | Started by hand: tries to build the mod for Mac, iOS and Android |

## Every hook

| Hook | Why it is needed |
|---|---|
| `PlayLayer::init` | Adds the character to a level when it opens |
| `PlayLayer::destroyPlayer` | The player died. Starts the lasers |
| `PlayLayer::delayedResetLevel` | The game's respawn timer calls this. While the lasers are busy, the call is ignored and the mod makes it later |
| `PlayLayer::resetLevel` | A new attempt starts. Brings the objects back, or keeps them gone if the player chose that |
| `PlayLayer::levelComplete` | The player won. Shows the angel |
| `PlayLayer::resume` | Closing the pause menu makes the game move again, so the level has to be stopped again if you are still dead |
| `PlayLayer::updateVisibility` | The game shows objects again when they come near the screen. Hides the destroyed ones again |
| `GJBaseGameLayer::update` | Moves the whole level forward. Skipped from the moment you die until you respawn |

Two hooks don't always call the original: `update` while the level stands still, and `delayedResetLevel` while the mod decides when to respawn. Both are what the feature consists of.

## How the level stands still

1. The hook on `update` skips the game's own code. It uses `Priority::VeryLate`, which means that it runs closest to that code. The hooks of other mods still run.
2. Particles and animations in the level run on their own. The mod pauses them one by one, but only inside the level's own layers. Nodes that belong to another mod (their ID starts with the mod's ID and a slash) are left alone, and so are menus and buttons.
3. The game's "New Best" texts and its timers for respawning and for the retry menu are paused too, but only until the lasers are done.

The level itself stays on the same frame until the next attempt starts. Everything that was paused is remembered and resumed then. If another mod prevents the respawn, the level goes on instead of standing still forever.

## Objects Stay Destroyed

This option is off by default. With it on, objects that he destroyed stay gone until the level is closed, so the level gets easier. That makes it a cheat, so:

- The level is put in Testmode for as long as something is missing. The game then saves no progress.
- Eclipse and Cheat API are told about it, if the player has them.
- Portals, orbs, pads, coins and other objects that change how a level is played can't be destroyed while it is on.

The other options don't make a level easier. The respawn time can be changed, but Eclipse, QOLMod and GDH have the same option and none of them counts it as cheating.

## Other mods it can use

| Mod | Needed? | Why |
|---|---|---|
| Eclipse | No | `registerCheat` gives Eclipse a function to ask "are objects missing right now?" |
| Cheat API | No | A shared list of active cheats. Gets one "started" and one "ended" message |

If they aren't installed, those calls do nothing.

## What could break it

- **A Geometry Dash update** that changes how dying or respawning works.
- **Another mod that changes the respawn time.** The time in this mod's settings wins while lasers are on.
- **Mods that replace the level's update completely** without calling the original. Then the level would not stand still.

## Questions a reviewer could ask

**What is `RESPAWN_TAG = 16`?**
The game waits with an action before it respawns the player. It gives this action the number 16 and uses that number itself to find it again. Eclipse finds it the same way. If a game update changes the number, the player still respawns, only always after the normal time.

**Why is `update` skipped instead of setting the game's speed to 0?**
Speed changes are used by levels and other mods, and the game remembers whether the speed was changed. Skipping the function changes no value that has to be restored.

**Why does `destroyPlayer` compare the children before and after the original?**
What is new afterwards is the game's own death effect. It is hidden, because he does the explosion and not the game.

**What happens to buttons I press while the level stands still?**
Nothing. When an attempt starts, the game itself forgets all earlier presses and checks which buttons are held down right now.

**What happens if I leave the level while the lasers fire?**
The character is a node in the level and is deleted together with it. Its destructor also forgets that the level was standing still.

**Why are there raw pointers to `GameObject`?**
The level owns its objects and deletes them after its nodes, so they are always still there while `GuardNode` exists.

**Why is there no lock (`std::mutex`)?**
Everything runs on the game's main thread.

**How is the size of a touching object found?**
`Touch.hpp` takes the four corners of what is visible on the screen and checks whether a circle around the player overlaps with that shape. Only what the player can see counts, not the hitbox.

**Is this allowed to show a real person?**
That is for the index staff to decide. It is a parody, and the mod says in its description and in a message after installing that it isn't made or endorsed by GothamChess. It also says that the voice when you win is an AI imitation from a meme on TikTok, and the description says that his two normal pictures are from Chess.com's GothamChess bot. He makes chess jokes about the player's mistakes, and nothing is said about the real person.
