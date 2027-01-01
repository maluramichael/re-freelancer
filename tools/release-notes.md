> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably the whole story, missions 1 to 13. Our test pilot gets through all of them, but missions 3, 4 and 8 to 13 are still really hard for a human. Multiplayer is planned, but not in yet.
>
> **Testers and helpers wanted.** Do you remember how Freelancer felt? Play a mission next to the original and tell us what is off: the handling of the ship, speeds, shields and damage, enemies, prices, or the texts and speech in your language. You need your copy of the game, no code. [How to help with testing](https://github.com/maluramichael/re-freelancer/blob/master/docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-freelancer).

re-freelancer, a new engine for Freelancer (2003). It is an early version: the story missions are in up to the thirteenth, but several of them are very hard and the game is not finished.

**What you need**
- Your own installed copy of Freelancer. No part of the game is included, and the engine only reads your copy.
- Windows. 64 bit Windows 10 and Windows 11 work. The programs are built for Windows XP SP3 and later, but they have not been tried on a real XP machine yet.
- Linux and Steam Deck, without Proton: `re-freelancer-linux-x86_64.tar.gz` ([how to install](https://github.com/maluramichael/re-freelancer/blob/master/docs/linux.md)). Not tried on a visible desktop yet.
- On macOS there is no download yet, you build it yourself ([macOS](https://github.com/maluramichael/re-freelancer/blob/master/docs/macos.md)).
- Only the German version 1.0 of the game has been tested so far.

**Install**
1. Download `re-freelancer-setup.exe` and start it. It is not signed, so Windows SmartScreen warns you: choose "More info", then "Run anyway".
2. The setup looks for your game. If the folder field is empty or wrong, click "Browse..." and pick the folder that contains `EXE` and `DATA`.
3. Click "Install". No administrator rights are needed.
4. Start "re-freelancer" from the Start menu and press "Play" in the launcher. It shows the game folder you chose in the setup.

Without an installer: unpack `re-freelancer-<version>-portable.zip` anywhere, start `re-freelancer-launcher.exe` and choose the game folder. To remove it, delete the folder; saved games and settings lie in it.

**New in this version: a universe to live in**

Life in space
- The factions fight on sight. Outside the story missions and jobs, enemies attack you and each other.
- Hit a ship and the fighters of its wing turn on you. Freighters fly on. Kills change how the factions stand to you.
- The patrols that came with 0.8.0 are no longer just scenery.

Factions
- Press F8, in flight or on a base, to see how every faction stands to you, from friend to enemy.
- A base of a faction that is hostile to you refuses to let you dock. This never happens during a story mission.

Program
- Your game folder may have letters that your Windows code page does not have. The launcher opens it; the setup cannot take it yet (see "Good to know").

**What you can do**
- Play the story from the first mission to the thirteenth. A test autopilot gets through each of them: 1 and 2 with the starting ship, 3 to 7 with the Defender (sold on the Battleship Missouri), 8 to 10 with the Hawk (sold on Kyushu, with six guns and a thruster), 11 to 13 with the Anubis (sold on the Osiris).
- Walk through the bases, talk in the bar, take jobs from the board, trade, and buy and sell equipment and ships.
- Meet patrols, traders and pirates on the way, and keep an eye on your standings (F8).
- Fly with mouse and keyboard: docking, trade lanes, jump gates, asteroid fields and nebulae. Right mouse button fires, R picks the nearest enemy, Q launches missiles, E drops mines, B pulls in loot.
- Change the keys in the options (F10) or in the launcher.
- The game saves at every launch and landing, after trading and at the save points of the missions, and you can save by hand on a base.

**Not there yet**
- The fights of missions 3, 4 and 8 to 13 are hard, expect to lose your ship and go on from the last save point. Buy the Hawk with a thruster before mission 8 and the Anubis before mission 11.
- Some mission details are still missing.
- No patrols that pay outside the job board.
- No joystick support.
- Cruise and trade lane speeds are estimates.

**Good to know**
- A console window flashes for a moment when the game starts.
- To change the game folder, choose another one in the launcher and press "Save".
- A game folder whose name does not fit the code page of your Windows (a Cyrillic name on a German one): the setup cannot take it, choose it in the launcher, again at each start.
- Your saved games (folder `saves`, the automatic one is `autosave.fl`) and settings (`freelancer.ini`) are in `%LOCALAPPDATA%\Programs\re-freelancer`. Uninstalling keeps them. If the folder of the program cannot be written, they and the log go to `%APPDATA%\re-freelancer`.
- If the game ends right after Play, the launcher says so and offers to open the log.
- Play does nothing? `freelancer.log` in the same folder says how far the start came and what was missing. Send it with your report.
- Something wrong? Report it with the [issue forms](https://github.com/maluramichael/re-freelancer/issues/new/choose), [how to help with testing](https://github.com/maluramichael/re-freelancer/blob/master/docs/testing.md) says what we need.

Freelancer is one of the classics we write fan engines for. You can find all of them on [games.devnetik.de](https://games.devnetik.de).
