// re-freelancer-launcher.exe: the launcher of anvil ("Big Box", docs/launcher.md there) with the controls of
// freelancer.h. Play writes what was changed to freelancer.ini beside the program and starts freelancer.exe. Switches
// for runs without a mouse: -data, -ini, -set <id or section.key or -switch>=<value>, -save, -play, -tab <page>,
// -shot <png>, -quit, -background, -size WxH, -scale N.
#ifdef _WIN32
#include <windows.h>

#include <cstdlib>
#endif

#include "freelancer.h"

#ifdef _WIN32
#pragma comment(linker,                                                                        \
                "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' " \
                "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace {

int launcher_main(int argc, char** argv) {
    fl::launcher::View view(fl::launcher::theme());
    fl::launcher::Launcher launcher(fl::launcher::info(), view);
    return re::launcher::ui::run(launcher, view, argc, argv);
}

}  // namespace

#ifdef _WIN32
// A window program: no console opens beside the launcher.
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return launcher_main(__argc, __argv);
}
#else
int main(int argc, char** argv) {
    return launcher_main(argc, argv);
}
#endif
