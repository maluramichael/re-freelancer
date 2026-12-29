# Help us test

You need your own copy of the game and an evening. No code, no tools. The best testers are people who remember how Freelancer felt.

The automated tests know that a mission can be won. They do not know whether the ship flies right. That is what we ask you for.

## How it works

1. Install the [latest release](https://github.com/maluramichael/re-freelancer/releases/latest) and point it to your game ([manual](manual.md)).
2. Play. A new game starts with mission 1, and after it you can fly, trade and take jobs.
3. Play the same spot in the original next to it, if you can run it, otherwise look at the video.
4. [Open an issue](https://github.com/maluramichael/re-freelancer/issues/new/choose) and tell us what differs. "Everything felt right" is a useful report too.

You do not have to finish anything. Ten minutes at one base or in one fight, looked at closely, help more than a quick run through.

## What the release can play

Probably the whole story: release 0.6.0 has all 13 missions, and our test pilot gets through all of them. The fights of missions 3, 4 and 9 to 13 are still really hard for a human: expect to lose your ship and go on from the last save point. There is no multiplayer yet. Before mission 9 buy the Hawk with a thruster, before missions 11 to 13 the Anubis. In the release you reach a mission by playing up to it. The next release and the source can [start in any mission](#start-in-a-mission). To only watch a mission, the launcher has "Story plays itself up to" under Workshop.

Two traps of 0.6.0 can end your campaign, both are fixed in the source:

- **Mission 12:** a countdown of ten minutes goes on after loading. If you reach the save point in the core of the lair too late, that save cannot be won any more. There is only one save file, so copy `autosave.fl` before the mission.
- **Offers of the story:** do not decline them. An offer declined a second time does not come back.

The source is ahead of that release, so some things you find may be fixed already. Say which version you played.

## Start in a mission

Comes with the next release, the source has it now. You need not play missions 1 to 8 to compare mission 9:

1. Open the launcher, page Workshop, group Testing.
2. Choose the mission at "Start in mission" and press Play. Without the launcher: `freelancer -mission M09` (`M01a`, `M01b`, `M02` to `M13`).
3. You play from the first moment of that mission, by hand. If you win it, the story goes on with the next one.

You get the ship, the guns and about the money a player has there, with full repair kits and shield batteries: up to mission 2 the first ship, then the Defender, for missions 8 to 10 the Hawk with a thruster, from mission 11 the Anubis. The factions feel about you as the story has it by then: Liberty hunts you after mission 4, Kusari after mission 8. If you lose the ship, you go on from the last save point of the mission as always.

**Your saved game stays as it was.** Nothing is saved in such a game, so what you reach in it is gone when you close it. The choice counts for one start.

To jump around while the game runs, also to any system and base, there is the [teleporter](manual.md#teleporter-for-testers).

## Missions

The video is ["Freelancer: The Storyline"](https://www.youtube.com/watch?v=ZqrMdUpE7kM), each link starts at that mission.

| Mission | Video |
|---|---|
| 1 Unsettling Developments | [9:28](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=568s) |
| 2 Hunt Down Ashcroft | [35:09](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=2109s) |
| 3 Expose the Traitor | [1:04:29](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=3869s) |
| 4 Escape from New York | [1:27:07](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=5227s) |
| 5 Find Dr. Sinclair | [1:54:09](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=6849s) |
| 6 Unsafe at Any Speed | [2:26:44](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=8804s) |
| 7 The Search for Kress | [2:46:16](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=9976s) |
| 8 Capture Tekagi's Transport | [3:19:35](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=11975s) |
| 9 Retrieve the Proteus Tome | [3:37:32](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=13052s) |
| 10 Into the Lion's Den | [3:59:01](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=14341s) |
| 11 Free President Jacobi | [4:27:38](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=16058s) |
| 12 On the Edge of Victory and Defeat | [4:55:46](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=17746s) |
| 13 The Trouble with Nomads | [5:08:29](https://www.youtube.com/watch?v=ZqrMdUpE7kM&t=18509s) |

What happens in each mission, with the traps: [loesungsweg.md](loesungsweg.md).

## What to look at

**Feel.** Does the ship turn, strafe and stop the way you remember? Does steering with the mouse feel too fast, too slow, too smooth? Does the camera follow as it did?

**Speed.** How long does a flight between two places take? Cruise engines, thruster and trade lanes: the speeds are partly estimates, so measure them if you can.

**Shields, hull and damage.** How many shots does an enemy take, with which gun? How fast does your shield come back, what does a battery or a nanobot give?

**Mechanics.** Docking, jump gates and jump holes, tractor beam, missiles and mines, the cargo hold, trade and repair prices, the dealers. Does anything work that should not, or the other way round?

**Enemies.** Are they in the same places, in the same number? When do they attack, and how do they fly?

**Mission flow.** Objectives, radio messages, cut scenes, music: at the right moment, in the right order? Do winning, losing and going on from a save point work?

**Languages.** The engine is developed with the German version 1.0 of the game. Other language versions are untested: if you have one, tell us whether texts and speech come out in your language, and whether anything is cut off, missing or shows broken letters. The few texts of the engine itself exist in English and German.

## What a good report has

- the mission or the system and base, and roughly where you were
- what happens here, and what the original does
- how you know: the real game, a video with the time, or your memory. Memory is fine, just say so
- a screenshot or a short clip if something can be seen
- the version of the engine (bottom left in the launcher), your system, and the version and language of your game

Numbers beat adjectives, but a feeling is a start. "The ship turns too slowly" is enough for us to go and measure it. If you can measure it yourself: "from the dock to the trade lane, 40 seconds in the original, 32 here".

Please do not attach files of the game. Screenshots and clips are fine.

Whoever sends a report that helps gets a place with their avatar in the [README](../README.md#contributors), if they like. Just say so in the issue.
