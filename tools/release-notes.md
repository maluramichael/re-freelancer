> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably the whole story, missions 1 to 13. Our test pilot gets through all of them, but missions 3, 4 and 8 to 13 are still really hard for a human. No multiplayer yet.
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

**New in this version: the story without traps**

Two traps of 0.6.0 that could end a campaign are fixed:
- A mission countdown stops when you load a save point, so a late save in mission 12 can still be won.
- A story offer you decline comes back the next time you visit that room.

Story and missions
- The offer, accept and decline scenes of the story play, and after the last mission the end credits of the original roll. Then free play goes on.
- Changes of your standing made by a mission now work as in the original and last into the next mission.
- Your rank in free play follows what you are worth.
- Start in any story mission with a fitting ship and money ("Start in mission" in the launcher, nothing is saved), or jump to any mission, system or base with the teleporter for testers (F10).

Flight and combat
- Every object is lit by the lights of its star system. Glowing materials and lit windows show on ships and stations.
- Your ship shows the equipment mounted on it and burns the flame of its own engine.
- Launching and docking look and move as in the original, with the cameras of the docks. Battleships are entered from below.
- Marks, edge pointers and a list of contacts for other ships, stations, gates and loot.
- The autopilot and docking find their way round obstacles.
- Missile turrets of stations and platforms fire, and their armour counts: they last much longer than before.
- Repair kits and shield batteries are used up for good. Dealers pay what the original pays for your old ship and equipment.

Bases and scenes
- Guests stand in the bar and are named under the cursor. Carts and floating ships at the equipment dealers.
- Cut scenes use their own lights, people in them look and reach, and rooms have their music and ambience.

Picture and program
- The software renderer uses several threads and can draw in half resolution.
- Performance display (Ctrl+F11, off by default).
- A broken game file ends in an error message, not in a crash or a hang.
- An unknown command line switch is refused, `-help` lists all of them.
- From source, the engine now also builds natively on macOS and Linux.

**What you can do**
- Play the story from the first mission to the thirteenth. A test autopilot gets through each of them: 1 and 2 with the starting ship, 3 to 7 with the Defender (sold on the Battleship Missouri), 8 to 10 with the Hawk (sold on Kyushu, with six guns and a thruster), 11 to 13 with the Anubis (sold on the Osiris).
- Walk through the bases, talk in the bar, take jobs from the board, trade, and buy and sell equipment and ships.
- Fly with mouse and keyboard: docking, trade lanes, jump gates, asteroid fields and nebulae. Right mouse button fires, R picks the nearest enemy, Q launches missiles, E drops mines, B pulls in loot.
- Change the keys in the options (F10) or in the launcher.
- Land or launch to save. A save also remembers the mission you are in.

**Not there yet**
- The fights of missions 3, 4 and 8 to 13 are hard, expect to lose your ship and go on from the last save point. Buy the Hawk with a thruster before mission 8 and the Anubis before mission 11.
- Some mission details are still missing.
- Patrols and traffic that pay, outside the job board.
- No joystick support.
- Cruise and trade lane speeds are estimates.

**Good to know**
- A console window flashes for a moment when the game starts.
- To change the game folder, choose another one in the launcher and press "Save".
- Your saved games (folder `saves`, the automatic one is `autosave.fl`) and settings (`freelancer.ini`) are in `%LOCALAPPDATA%\Programs\re-freelancer`. Uninstalling keeps them.
- Play does nothing? `freelancer.log` in the same folder says how far the start came and what was missing. Send it with your report.
- Folder names with characters outside your Windows code page are not supported.
- Something wrong? Report it with the [issue forms](https://github.com/maluramichael/re-freelancer/issues/new/choose), [how to help with testing](https://github.com/maluramichael/re-freelancer/blob/master/docs/testing.md) says what we need.

Freelancer is one of the classics we are rebuilding. You can find all of them on [games.devnetik.de](https://games.devnetik.de).
