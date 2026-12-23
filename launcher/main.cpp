// re-freelancer-launcher.exe: the launcher of anvil ("Big Box", docs/launcher.md there) with the controls of
// freelancer.h. Play writes what was changed to freelancer.ini beside the program and starts freelancer.exe. Switches
// for runs without a mouse: -data, -ini, -set <id or section.key or -switch>=<value>, -save, -play, -tab <page>,
// -shot <png>, -quit, -background, -size WxH, -scale N.
#include <windows.h>

#include <cstdlib>

#include "freelancer.h"

#pragma comment(linker,                                                                        \
                "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' " \
                "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

// A window program: no console opens beside the launcher.
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    fl::launcher::View view(fl::launcher::theme());
    fl::launcher::Launcher launcher(fl::launcher::info(), view);
    return re::launcher::ui::run(launcher, view, __argc, __argv);
}
