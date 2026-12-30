<img src="logo.png" width="120" alt="Evil GothamChess logo">

# Evil GothamChess

A [Geode](https://geode-sdk.org) mod for Geometry Dash. He sits in the bottom right corner and watches you play.

- When you **die**, the level freezes until you respawn. He stares at you for a moment, then lasers what killed you and blows up everything around you.
- With a chance of **1 in 10** he goes on a rampage and destroys everything on screen.
- When you **beat the level**, he turns into a glowing angel and celebrates with you.

Destroyed objects are back in your next attempt, unless you turn on Objects Stay Destroyed.

## Settings

| Setting | What it does |
|---|---|
| Only Show On Death | Hides him while you play |
| Disable In Practice Mode | Hides him in practice mode |
| Shoot Lasers | Turn it off and he only gets angry and talks when you die |
| Respawn Time | Seconds between dying and respawning, 2 by default. The lasers speed up to fit |
| Only Destroy What Killed You | Spares everything around you |
| Objects Stay Destroyed | Destroyed objects stay gone until you leave the level. Off by default. **Counts as cheating**, see below |
| Allow Rampage, Rampage Odds | Whether he goes on rampages and how rare they are |
| Angel When You Win, Celebration Audio | What happens when you beat a level. You can use your own audio file |
| Speech Bubbles, Talk While Playing | Whether and when he talks |
| Size, Stay Inside 16:9 | How big he is, and whether he stays in the picture when you crop an ultrawide recording |

There are also volume settings for the lasers and the celebration.

## Cheating

Objects Stay Destroyed makes levels easier, so it counts as cheating. While objects are missing, the level is in Testmode, so the game says so on the screen and saves no progress. The mod also reports it to Eclipse and Cheat API, if you have them. Mega Hack, QOLMod and GDH have no known way for another mod to report a cheat, so their indicators can still be green.

Nothing else makes levels easier. The rest is for show, except for Respawn Time, which only changes how long you wait after dying.

## Install

You need Windows, Geometry Dash 2.2091 and Geode 6.2.0 or newer.

1. Download the `.geode` file from [Releases](../../releases).
2. Put it in the `geode/mods` folder inside your Geometry Dash folder.
3. Restart the game.

## Code

[HOW_IT_WORKS.md](HOW_IT_WORKS.md) explains every file and every hook.

## Made with AI

The code was written by Claude (by Anthropic), based on the ideas and feedback of KSol72. The angel picture, the laser sounds and most of his lines were made with AI too.

The voice when you win is not the real GothamChess. It is an AI imitation from a meme video on TikTok, and can be turned off or replaced in the settings. His two normal pictures are from Chess.com's GothamChess bot.

## Parody

This is a fan-made parody. It is not made or endorsed by GothamChess, Chess.com or RobTop.

## Contact

Questions, ideas or bugs? Open an [issue](../../issues) or message **KSol** on Discord.
