// Everything that touches Windows power management lives here.
#pragma once
#include <windows.h>
#include <powrprof.h>

static const wchar_t* REG_KEY = L"Software\\Sahran";

static DWORD regGet(const wchar_t* name, DWORD def) {
    DWORD v = 0, sz = sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER, REG_KEY, name, RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS ? v : def;
}
static bool regSet(const wchar_t* name, DWORD v) {
    return RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, name, REG_DWORD, &v, sizeof v) == ERROR_SUCCESS;
}

// ---- keeping awake ----
// A power request (visible in `powercfg /requests`) plus SetThreadExecutionState as an independent second mechanism.
// Windows drops both by itself if the process dies.
static bool keepAwake(bool on, bool screen) {
    static HANDLE req = nullptr; static bool sys = false, disp = false;
    if (!req && on) {
        REASON_CONTEXT rc = {}; rc.Version = POWER_REQUEST_CONTEXT_VERSION; rc.Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING;
        rc.Reason.SimpleReasonString = const_cast<LPWSTR>(L"Sahran is keeping this PC awake");
        req = PowerCreateRequest(&rc); if (req == INVALID_HANDLE_VALUE) req = nullptr;
    }
    bool wantDisp = on && screen;
    if (req) {
        if (on && !sys) sys = PowerSetRequest(req, PowerRequestSystemRequired) != 0;
        if (!on && sys) { PowerClearRequest(req, PowerRequestSystemRequired); sys = false; }
        if (wantDisp && !disp) disp = PowerSetRequest(req, PowerRequestDisplayRequired) != 0;
        if (!wantDisp && disp) { PowerClearRequest(req, PowerRequestDisplayRequired); disp = false; }
    }
    EXECUTION_STATE f = ES_CONTINUOUS;
    if (on) f |= ES_SYSTEM_REQUIRED;
    if (wantDisp) f |= ES_DISPLAY_REQUIRED;
    bool state = SetThreadExecutionState(f) != 0;
    return !on || state || (sys && (!wantDisp || disp));
}

// ---- lid ----
// "Lid closed" is a setting of the active power plan, not something an app can hold open. We change only the plugged-in
// value, remember the old one in the registry first, and put it back on stop, quit, sign-out, or the next launch after a crash.
static const GUID SUB_BUTTONS = { 0x4f971e89, 0xeebd, 0x4455, { 0xa8, 0xde, 0x9e, 0x59, 0x04, 0x0e, 0x73, 0x47 } };
static const GUID LID_ACTION  = { 0x5ca83367, 0x6e45, 0x459f, { 0xa2, 0x7b, 0x47, 0x6b, 0x1d, 0x01, 0xc9, 0x36 } };

static bool lidApplyScheme(const GUID& scheme) {     // re-activating the current plan makes the new value take effect
    GUID* act = nullptr; bool ok = false;
    if (PowerGetActiveScheme(nullptr, &act) == ERROR_SUCCESS) {
        ok = !IsEqualGUID(*act, scheme) || PowerSetActiveScheme(nullptr, act) == ERROR_SUCCESS;
        LocalFree(act);
    }
    return ok;
}
static void lidRestore() {
    GUID scheme; DWORD sz = sizeof scheme;
    if (RegGetValueW(HKEY_CURRENT_USER, REG_KEY, L"LidPlan", RRF_RT_REG_BINARY, nullptr, &scheme, &sz) != ERROR_SUCCESS || sz != sizeof scheme) return;
    DWORD old = regGet(L"LidOld", 1), now = 0; if (old > 3) old = 1;   // 0 nothing, 1 sleep, 2 hibernate, 3 shut down
    // If someone changed it in Control Panel meanwhile, their choice wins.
    if (PowerReadACValueIndex(nullptr, &scheme, &SUB_BUTTONS, &LID_ACTION, &now) == ERROR_SUCCESS && now == 0) {
        if (PowerWriteACValueIndex(nullptr, &scheme, &SUB_BUTTONS, &LID_ACTION, old) != ERROR_SUCCESS) return;   // keep the record, retry later
        lidApplyScheme(scheme);
    }
    RegDeleteKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"LidPlan");
    RegDeleteKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"LidOld");
}
static bool lidIgnore() {
    GUID* act = nullptr; DWORD old = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, REG_KEY, L"LidPlan", RRF_RT_REG_BINARY, nullptr, nullptr, nullptr) == ERROR_SUCCESS) return true;
    if (PowerGetActiveScheme(nullptr, &act) != ERROR_SUCCESS) return false;
    GUID scheme = *act; LocalFree(act);
    if (PowerReadACValueIndex(nullptr, &scheme, &SUB_BUTTONS, &LID_ACTION, &old) != ERROR_SUCCESS) return false;
    if (old == 0) return true;                       // already "do nothing"
    if (!regSet(L"LidOld", old) || RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"LidPlan", REG_BINARY, &scheme, sizeof scheme) != ERROR_SUCCESS) return false;
    if (PowerWriteACValueIndex(nullptr, &scheme, &SUB_BUTTONS, &LID_ACTION, 0) == ERROR_SUCCESS && lidApplyScheme(scheme)) return true;
    lidRestore(); return false;
}

// ---- hardware ----
static bool hasLid() {
#ifdef DEMO_LAPTOP
    return true;
#else
    SYSTEM_POWER_CAPABILITIES c = {}; return GetPwrCapabilities(&c) && c.LidPresent;
#endif
}
static bool hasBattery() {
#ifdef DEMO_LAPTOP
    return true;
#else
    SYSTEM_POWER_STATUS s; return GetSystemPowerStatus(&s) && s.BatteryFlag != 255 && !(s.BatteryFlag & 128);
#endif
}
static bool onBattery() { SYSTEM_POWER_STATUS s; return GetSystemPowerStatus(&s) && s.ACLineStatus == 0; }
static bool batteryLow() { SYSTEM_POWER_STATUS s; return GetSystemPowerStatus(&s) && s.ACLineStatus == 0 && s.BatteryLifePercent <= 20; }
