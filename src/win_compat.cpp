// Replacement for SDL 1.2's SDLmain.lib, which was built against an obsolete
// MSVC CRT and deadlocks under the modern runtime (its WinMain never reaches
// main()). We instead provide our own GUI entry point: redirect stdio to
// files (so error messages are captured, exactly like the original release)
// and call the real main().
#ifdef WIN32
#include <cstdio>
#include <windows.h>

extern int main(int argc, char *argv[]);

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
  freopen("stdout.txt", "w", stdout);
  freopen("stderr.txt", "w", stderr);
  return main(__argc, (char **)__argv);
}
#endif
