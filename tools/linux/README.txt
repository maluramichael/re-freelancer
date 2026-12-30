re-freelancer for Linux and the Steam Deck (x86_64)

A new engine for Freelancer (2003). It brings no game files: you need the folder of
your own installation (with EXE and DATA). Saved games of your original are not used.

1. Unpack the archive to a folder you may write to, for example
   ~/Games/re-freelancer. Settings, save games and logs are kept there, beside the
   programs.
2. Copy the folder of your installed game to this computer, or use the one that
   Wine, Lutris or Steam's Proton made. The game's files are only read.
3. Start ./re-freelancer-launcher, choose that folder and press Play. A game
   folder the programs lie in is taken without asking.

Without the launcher:  ./freelancer -data ~/Games/Freelancer

Steam (also on the Steam Deck, in desktop mode): Games, Add a Non-Steam Game,
Browse, pick re-freelancer-launcher. Do not switch on Proton for it.

Needed: a 64-bit system with glibc 2.28 or newer (Debian 10, Ubuntu 20.04,
Fedora 29, SteamOS 3 or later), FreeType, fontconfig, X11 or Wayland and a
graphics driver with OpenGL 3.3 or newer. SDL2 and the parts of FFmpeg that play
the films are built into the programs. The button that opens a folder dialog uses
zenity or kdialog; without them type or paste the path.

An update: unpack the new archive over the old folder. Your settings and save
games stay.

Manual, source and bug reports: https://github.com/maluramichael/re-freelancer
Licences: LICENSE.txt, NOTICE.txt, THIRD_PARTY.txt, SDL2-LICENSE.txt and
FFmpeg-LICENSE.txt
