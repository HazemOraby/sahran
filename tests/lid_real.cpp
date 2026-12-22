// For CI only: changes the real lid setting of this machine's power plan and puts it back. Prints what Windows reports.
#include "../src/power.h"
#include <cstdio>
#include <cstring>
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    bool ok = true;
    if (!strcmp(argv[1], "on")) ok = lidIgnore(); else lidRestore();
    GUID* act = nullptr; DWORD v = 99; if (PowerGetActiveScheme(nullptr, &act)) return 3;
    if (PowerReadACValueIndex(nullptr, act, &SUB_BUTTONS, &LID_ACTION, &v)) return 4;
    printf("%lu\n", v); return ok ? 0 : 1;
}
