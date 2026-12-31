// Launch the copy of the tutorial sealed in the macOS application.
// The separate run.sh calls the same Lua interpreter with an editable script.
#include <libgen.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void) {
    char executable[PATH_MAX], resolved[PATH_MAX];
    uint32_t size = sizeof executable;
    if (_NSGetExecutablePath(executable, &size) != 0 ||
        !realpath(executable, resolved) || chdir(dirname(resolved)) != 0 ||
        chdir("../Resources") != 0) {
        perror("Harfang Leap Motion resources");
        return 1;
    }
    execl("../MacOS/lua", "lua", "-E", "-e",
          "package.cpath='../Frameworks/?.so'; package.path='./?.lua;./?/init.lua'; "
          "print('HARFANG 3D  /  Hand tracking by Ultraleap')",
          "input_leap_motion.lua", (char *)NULL);
    perror("Harfang Leap Motion Lua");
    return 1;
}
