// Checks that the lid setting is always put back, against a fake power plan. Your real settings are not touched.
#include <windows.h>
#include <powrprof.h>
#include <cstdio>

static GUID plan = { 1, 2, 3, { 4, 5, 6, 7, 8, 9, 10, 11 } }; static DWORD lid = 1, applied = 0; static bool denyWrite = false;
static DWORD fakeActive(HKEY, GUID** g) { *g = (GUID*)LocalAlloc(0, sizeof(GUID)); **g = plan; return 0; }
static DWORD fakeSet(HKEY, const GUID*) { applied++; return 0; }
static DWORD fakeRead(HKEY, const GUID*, const GUID*, const GUID*, DWORD* v) { *v = lid; return 0; }
static DWORD fakeWrite(HKEY, const GUID*, const GUID*, const GUID*, DWORD v) { if (denyWrite) return ERROR_ACCESS_DENIED; lid = v; return 0; }
#define PowerGetActiveScheme fakeActive
#define PowerSetActiveScheme fakeSet
#define PowerReadACValueIndex fakeRead
#define PowerWriteACValueIndex fakeWrite
#include "../src/power.h"

static int failed = 0;
static void check(const char* what, bool ok) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) failed++; }
static bool saved() { return RegGetValueW(HKEY_CURRENT_USER, REG_KEY, L"LidPlan", RRF_RT_REG_BINARY, 0, 0, 0) == ERROR_SUCCESS; }

int main() {
    if (saved()) { printf("Sahran is in use on this account; quit it first.\n"); return 2; }
    lid = 1; regSet(L"LidOld", 999); check("a damaged record falls back to sleep", RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"LidPlan", REG_BINARY, &plan, sizeof plan) == 0 && (lid = 0, lidRestore(), lid == 1));
    lid = 1; applied = 0; check("turning on sets 'do nothing'", lidIgnore() && lid == 0 && applied == 1);
    check("turning on twice keeps the original", lidIgnore() && regGet(L"LidOld", 99) == 1);
    lidRestore(); check("turning off restores sleep", lid == 1 && !saved());
    lid = 2; lidIgnore(); lidRestore(); check("hibernate is restored as hibernate", lid == 2);
    lid = 0; check("already 'do nothing' is left alone", lidIgnore() && !saved()); lidRestore(); check("  and stays that way", lid == 0);
    lid = 1; lidIgnore(); lid = 3; lidRestore(); check("a change made by the user meanwhile wins", lid == 3 && !saved());
    lid = 1; denyWrite = true; check("denied by policy reports failure", !lidIgnore() && lid == 1); denyWrite = false; lidRestore(); check("  and leaves nothing behind", !saved() && lid == 1);
    lid = 1; lidIgnore(); denyWrite = true; lidRestore(); check("failed restore keeps the record", saved()); denyWrite = false; lidRestore(); check("  so the next launch can finish it", lid == 1 && !saved());
    lid = 1; lidIgnore(); check("same plan is not a change", !lidPlanChanged()); plan.Data1 = 9; check("switching plans is noticed", lidPlanChanged()); plan.Data1 = 1; lidRestore();
    printf(failed ? "%d failed\n" : "all passed\n", failed); return failed != 0;
}
