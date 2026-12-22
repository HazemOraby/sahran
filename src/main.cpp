// Sahran - keeps a Windows PC awake while it is switched on.
// SPDX-License-Identifier: MIT
#define NOMINMAX
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <usp10.h>
#include <dwmapi.h>
#include <algorithm>
#include <string>
#include <vector>
using std::min; using std::max;
#include <gdiplus.h>
#include "power.h"
#include "strings.h"
using namespace Gdiplus;

static const wchar_t* APP = L"Sahran";
static const wchar_t* CLS = L"SahranWnd";
static const wchar_t* RUN_KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

enum { WM_TRAY = WM_APP + 1, T_TICK = 1, T_ANIM = 2 };
enum { M_TOGGLE = 10, M_OPEN, M_QUIT, M_MANUAL, M_TIME = 100, M_APP = 200 };
enum Item { NONE, EYE, LANG, STOP, SCREEN, LID, BATTERY, AUTOSTART };
static const int DURATIONS[6] = { 30, 60, 120, 240, 480, 720 };    // minutes

// Layout, in 96-dpi units
static const float W = 360, EX = 180, EY = 142, R = 84, ROWS_Y = 342, ROW_H = 44, PAD = 20;

static HWND g_wnd;
static bool g_on, g_fail, g_screen, g_lid, g_battStop, g_autostart, g_onBatt, g_toldTray, g_focusVis;
static Lang g_lang;
static Item g_hot, g_down, g_focus = EYE;
static std::vector<Item> g_rows;
static ULONGLONG g_since; static int g_minutes;                    // g_minutes 0 = no time limit
static HANDLE g_app; static std::wstring g_appName;                // process we are waiting for
static float g_eye, g_scale = 1; static UINT g_taskbarMsg;
static HICON g_icoOn, g_icoOff;

static const Strings& T() { return STR[g_lang]; }
static float S(float v) { return v * g_scale; }
static float winH() { return ROWS_Y + ROW_H * g_rows.size() + PAD; }
static void refresh() { InvalidateRect(g_wnd, nullptr, FALSE); }

// ---------- drawing ----------
static const Color BG(255, 20, 23, 42), PANEL(255, 32, 36, 62), HOT(255, 42, 47, 80), INK(255, 243, 240, 230), DIM(255, 166, 172, 204),
                   AMBER(255, 255, 186, 56), DUSK(255, 52, 58, 96), NAVY(255, 24, 26, 46), CREAM(255, 255, 250, 238), TRACK(255, 84, 91, 134);

static Color mix(Color a, Color b, float t) {
    auto m = [&](int x, int y) { return (BYTE)(x + (y - x) * t); };
    return Color(255, m(a.GetR(), b.GetR()), m(a.GetG(), b.GetG()), m(a.GetB(), b.GetB()));
}
static void disc(Graphics& g, Color c, float x, float y, float r) { SolidBrush b(c); g.FillEllipse(&b, x - r, y - r, 2 * r, 2 * r); }

// The mark: an eye with a crescent moon in it. t = 1 wide open, t = 0 asleep.
static void drawEye(Graphics& g, float cx, float cy, float r, float t) {
    Color line = mix(Color(255, 196, 202, 232), NAVY, t);
    disc(g, mix(DUSK, AMBER, t), cx, cy, r);
    float w = r * .66f, h = r * .6f, top = cy - h * (2 * t - 1), bot = cy + h;
    GraphicsPath p;
    p.AddBezier(cx - w, cy, cx - w * .45f, top, cx + w * .45f, top, cx + w, cy);
    if (t > .02f) {
        p.AddBezier(cx + w, cy, cx + w * .45f, bot, cx - w * .45f, bot, cx - w, cy); p.CloseFigure();
        SolidBrush white(CREAM); g.FillPath(&white, &p);
        GraphicsState st = g.Save(); g.SetClip(&p, CombineModeIntersect);
        disc(g, NAVY, cx, cy, r * .33f);
        disc(g, AMBER, cx, cy, r * .2f); disc(g, NAVY, cx + r * .1f, cy - r * .05f, r * .165f);
        g.Restore(st);
    }
    Pen pen(line, r * .085f); pen.SetLineJoin(LineJoinRound); pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
    g.DrawPath(&pen, &p);
    if (t < .5f) {
        Pen l(Color((BYTE)(255 * (1 - 2 * t)), line.GetR(), line.GetG(), line.GetB()), r * .085f); l.SetStartCap(LineCapRound); l.SetEndCap(LineCapRound);
        g.DrawLine(&l, cx, cy + h * .75f, cx, cy + h * 1.08f);
        g.DrawLine(&l, cx - w * .5f, cy + h * .56f, cx - w * .65f, cy + h * .86f);
        g.DrawLine(&l, cx + w * .5f, cy + h * .56f, cx + w * .65f, cy + h * .86f);
    }
}
static HICON makeIcon(bool on) {
    int s = max(16, GetSystemMetrics(SM_CXSMICON)) * 2;
    Bitmap bmp(s, s, PixelFormat32bppARGB); Graphics g(&bmp); g.SetSmoothingMode(SmoothingModeAntiAlias);
    drawEye(g, s / 2.f, s / 2.f, s / 2.f - .5f, on ? 1.f : 0.f);
    HICON h = nullptr; bmp.GetHICON(&h); return h;
}
enum Align { START, CENTER, END };
// Uniscribe shapes and measures Arabic properly. START/END follow the reading direction.
static void text(Graphics& g, const wchar_t* s, float px, bool bold, Color c, float x, float y, float w, float h, Align al) {
    HDC dc = g.GetHDC();
    HFONT f = CreateFontW(-(int)(S(px) + .5f), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    HGDIOBJ old = SelectObject(dc, f); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, c.ToCOLORREF());
    RECT q = { (int)S(x), (int)S(y), (int)S(x + w), (int)S(y + h) };
    bool rtl = T().rtl, right = (al == START) == rtl; int n = lstrlenW(s); SCRIPT_STRING_ANALYSIS ssa = nullptr;
    HRESULT ok = ScriptStringAnalyse(dc, s, n, n * 3 / 2 + 16, -1, SSA_GLYPHS | SSA_FALLBACK | (rtl ? SSA_RTL : 0), 0, nullptr, nullptr, nullptr, nullptr, nullptr, &ssa);
    const SIZE* sz = SUCCEEDED(ok) ? ScriptString_pSize(ssa) : nullptr;
    if (sz && sz->cx <= q.right - q.left) {
        int left = al == CENTER ? (q.left + q.right - sz->cx) / 2 : right ? q.right - sz->cx : q.left;
        ScriptStringOut(ssa, left, (q.top + q.bottom - sz->cy) / 2, 0, nullptr, 0, 0, FALSE);
    } else                                                          // too long: let GDI cut it with an ellipsis
        DrawTextW(dc, s, -1, &q, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS | (al == CENTER ? DT_CENTER : right ? DT_RIGHT : DT_LEFT) | (rtl ? DT_RTLREADING : 0));
    if (ssa) ScriptStringFree(&ssa);
    SelectObject(dc, old); DeleteObject(f); g.ReleaseHDC(dc);
}
static void roundRect(GraphicsPath& p, float x, float y, float w, float h, float r) {
    x = S(x); y = S(y); w = S(w); h = S(h); float d = S(r) * 2;
    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90); p.CloseFigure();
}
static float mx(float x, float w) { return T().rtl ? W - x - w : x; }    // mirror for right-to-left
static RectF itemRect(Item i) {
    if (i == EYE) return RectF(EX - R, EY - R, 2 * R, 2 * R);
    if (i == LANG) return RectF(mx(W - 16 - 72, 72), 14, 72, 30);
    for (size_t n = 0; n < g_rows.size(); n++) if (g_rows[n] == i) return RectF(PAD, ROWS_Y + ROW_H * n, W - 2 * PAD, ROW_H);
    return RectF();
}
static bool isSet(Item i) { return i == SCREEN ? g_screen : i == LID ? g_lid : i == BATTERY ? g_battStop : g_autostart; }
static std::wstring stopValue() {
    if (g_app) { wchar_t b[300]; wsprintfW(b, T().stopApp, g_appName.c_str()); return b; }
    for (int i = 0; i < 6; i++) if (g_minutes == DURATIONS[i]) return T().durations[i];
    return T().stopManual;
}
static ULONGLONG secondsOn() { return (GetTickCount64() - g_since) / 1000; }

static void paint(HDC hdc, int cw, int ch) {
    HDC mem = CreateCompatibleDC(hdc); HBITMAP bm = CreateCompatibleBitmap(hdc, cw, ch); HGDIOBJ obm = SelectObject(mem, bm);
    {
        Graphics g(mem); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf); g.Clear(BG);
        const Strings& t = T();

        RectF lr = itemRect(LANG); GraphicsPath lp; roundRect(lp, lr.X, lr.Y, lr.Width, lr.Height, 14.9f);
        SolidBrush lb(g_hot == LANG ? HOT : PANEL); g.FillPath(&lb, &lp);
        text(g, t.otherLang, 13, false, INK, lr.X, lr.Y, lr.Width, lr.Height, CENTER);

        drawEye(g, S(EX), S(EY), S(R + (g_down == EYE ? -4.f : g_hot == EYE ? 3.f : 0.f)), g_eye);

        text(g, g_fail ? t.failed : g_on ? t.on : t.off, 24, true, INK, 10, 238, W - 20, 38, CENTER);
        const wchar_t* hint = g_fail ? t.hintRetry : !g_on ? t.hintOff : g_onBatt ? t.hintBattery : t.hintOn;
        if (g_on) {
            int s = (int)secondsOn(); wchar_t b[64];
            if (g_minutes && !g_app) { s = max(0, g_minutes * 60 - s); wsprintfW(b, t.timeLeft, s / 3600, s / 60 % 60, s % 60); }
            else wsprintfW(b, L"%02d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
            text(g, b, 16, false, AMBER, 10, 274, W - 20, 24, CENTER);
        }
        text(g, hint, 14, false, DIM, 10, g_on ? 299.f : 280.f, W - 20, 24, CENTER);

        GraphicsPath panel; roundRect(panel, PAD, ROWS_Y, W - 2 * PAD, ROW_H * g_rows.size(), 12);
        SolidBrush pb(PANEL); g.FillPath(&pb, &panel);
        for (Item i : g_rows) {
            RectF r = itemRect(i);
            if (g_hot == i) {
                GraphicsState st = g.Save(); g.SetClip(&panel);
                SolidBrush hb(HOT); g.FillRectangle(&hb, S(r.X), S(r.Y), S(r.Width), S(r.Height)); g.Restore(st);
            }
            if (i == STOP) {
                text(g, t.stop, 15, false, INK, mx(PAD + 14, 70), r.Y, 70, r.Height, START);
                text(g, stopValue().c_str(), 15, false, AMBER, mx(PAD + 84, 204), r.Y, 204, r.Height, END);
                float cx = mx(W - PAD - 24, 9) + 4.5f, cy = r.Y + r.Height / 2;
                Pen c(DIM, S(1.8f)); c.SetStartCap(LineCapRound); c.SetEndCap(LineCapRound);
                g.DrawLine(&c, S(cx - 4), S(cy - 1.5f), S(cx), S(cy + 2.5f)); g.DrawLine(&c, S(cx), S(cy + 2.5f), S(cx + 4), S(cy - 1.5f));
                continue;
            }
            const wchar_t* label = i == SCREEN ? t.screen : i == LID ? t.lid : i == BATTERY ? t.battery : t.autostart;
            text(g, label, 15, false, INK, mx(PAD + 14, 236), r.Y, 236, r.Height, START);
            bool v = isSet(i); float x = mx(W - PAD - 14 - 38, 38), y = r.Y + (r.Height - 22) / 2;
            GraphicsPath sw; roundRect(sw, x, y, 38, 22, 10.9f); SolidBrush sb(v ? AMBER : TRACK); g.FillPath(&sb, &sw);
            bool right = v != t.rtl;
            disc(g, v ? NAVY : INK, S(x + (right ? 27.f : 11.f)), S(y + 11), S(8));
        }
        if (g_focusVis) {
            RectF r = itemRect(g_focus); Pen p(INK, S(2));
            if (g_focus == EYE) g.DrawEllipse(&p, S(r.X - 8), S(r.Y - 8), S(r.Width + 16), S(r.Height + 16));
            else { GraphicsPath fp; roundRect(fp, r.X + 1, r.Y + 1, r.Width - 2, r.Height - 2, g_focus == LANG ? 13.9f : 10.f); g.DrawPath(&p, &fp); }
        }
    }
    BitBlt(hdc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY); SelectObject(mem, obm); DeleteObject(bm); DeleteDC(mem);
}

// ---------- tray ----------
static void tray(DWORD msg, const wchar_t* balloon = nullptr) {
    NOTIFYICONDATAW n = {}; n.cbSize = sizeof n; n.hWnd = g_wnd; n.uID = 1;
    n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; n.uCallbackMessage = WM_TRAY; n.hIcon = g_on ? g_icoOn : g_icoOff;
    lstrcpynW(n.szTip, g_on ? T().tipOn : T().tipOff, ARRAYSIZE(n.szTip));
    if (balloon) { n.uFlags |= NIF_INFO; lstrcpynW(n.szInfo, balloon, ARRAYSIZE(n.szInfo)); lstrcpynW(n.szInfoTitle, APP, ARRAYSIZE(n.szInfoTitle)); n.dwInfoFlags = NIIF_INFO; }
    Shell_NotifyIconW(msg, &n);
}

// ---------- actions ----------
static void forgetApp() { if (g_app) CloseHandle(g_app); g_app = nullptr; g_appName.clear(); }

static void apply() {
    g_fail = !keepAwake(g_on, g_screen);
    if (g_fail) { g_on = false; keepAwake(false, false); }
    if (g_on && g_lid) { if (!lidIgnore()) { g_lid = false; regSet(L"LidClosed", 0); tray(NIM_MODIFY, T().nLidFailed); } }
    else lidRestore();
}
static void setOn(bool on, const wchar_t* why = nullptr) {
    g_on = on; g_since = GetTickCount64();
    if (!on) forgetApp();
    apply();
    BOOL anim = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim, 0);
    if (anim && IsWindowVisible(g_wnd)) SetTimer(g_wnd, T_ANIM, 15, nullptr); else g_eye = g_on ? 1.f : 0.f;
    tray(NIM_MODIFY, why); refresh();
}
static std::wstring exePath() { wchar_t p[1024]; DWORD n = GetModuleFileNameW(nullptr, p, 1024); return std::wstring(p, n); }
static bool readAutostart() { return RegGetValueW(HKEY_CURRENT_USER, RUN_KEY, APP, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS; }
static void writeAutostart(bool on) {
    if (on) { std::wstring v = L"\"" + exePath() + L"\" --tray"; RegSetKeyValueW(HKEY_CURRENT_USER, RUN_KEY, APP, REG_SZ, v.c_str(), (DWORD)((v.size() + 1) * 2)); }
    else RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN_KEY, APP);
    g_autostart = readAutostart();
}
static void showWnd() { ShowWindow(g_wnd, IsIconic(g_wnd) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(g_wnd); refresh(); }

// ---------- menus ----------
struct OpenApp { DWORD pid; std::wstring name, title; };
static BOOL CALLBACK collectApps(HWND h, LPARAM l) {
    auto& v = *(std::vector<OpenApp>*)l; wchar_t title[80]; DWORD pid = 0; BOOL cloaked = FALSE;
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER) || (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) || !GetWindowTextW(h, title, 80)) return TRUE;
    DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked); if (cloaked) return TRUE;
    GetWindowThreadProcessId(h, &pid); if (pid == GetCurrentProcessId()) return TRUE;
    for (auto& a : v) if (a.pid == pid) return TRUE;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid); if (!p) return TRUE;
    wchar_t path[1024]; DWORD n = 1024; BOOL ok = QueryFullProcessImageNameW(p, 0, path, &n); CloseHandle(p); if (!ok) return TRUE;
    std::wstring name(path, n); name = name.substr(name.find_last_of(L'\\') + 1);
    size_t dot = name.find_last_of(L'.'); if (dot != std::wstring::npos) name.resize(dot);
    // These host other windows and never close, so waiting for them would wait forever.
    if (!lstrcmpiW(name.c_str(), L"explorer") || !lstrcmpiW(name.c_str(), L"ApplicationFrameHost") || !lstrcmpiW(name.c_str(), L"TextInputHost")) return TRUE;
    if (name.size() > 40) name.resize(40);
    v.push_back({ pid, name, title }); return v.size() < 40;
}
static void fillStopMenu(HMENU m, std::vector<OpenApp>& apps) {
    EnumWindows(collectApps, (LPARAM)&apps);
    AppendMenuW(m, MF_STRING | (!g_minutes && !g_app ? MF_CHECKED : 0), M_MANUAL, T().stopManual);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    for (int i = 0; i < 6; i++) AppendMenuW(m, MF_STRING | (!g_app && g_minutes == DURATIONS[i] ? MF_CHECKED : 0), M_TIME + i, T().durations[i]);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    HMENU sub = CreatePopupMenu(); DWORD cur = g_app ? GetProcessId(g_app) : 0;
    for (size_t i = 0; i < apps.size(); i++) {
        std::wstring s, raw = apps[i].name + L": " + apps[i].title;
        for (wchar_t c : raw) { if (c == L'&') s += c; s += c == L'\t' ? L' ' : c; }
        AppendMenuW(sub, MF_STRING | (apps[i].pid == cur ? MF_CHECKED : 0), M_APP + i, s.c_str());
    }
    if (apps.empty()) AppendMenuW(sub, MF_STRING | MF_GRAYED, 0, T().noApps);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)sub, T().stopAppMenu);
}
static void act(Item i);
static void command(int c, const std::vector<OpenApp>& apps) {
    if (c == M_TOGGLE) setOn(!g_on);
    else if (c == M_OPEN) showWnd();
    else if (c == M_QUIT) DestroyWindow(g_wnd);
    else if (c > 0 && c < M_MANUAL) act((Item)c);
    else if (c >= M_MANUAL) {
        // Choosing when to stop also starts it: the countdown begins now.
        int minutes = c >= M_TIME && c < M_TIME + 6 ? DURATIONS[c - M_TIME] : 0; HANDLE p = nullptr; std::wstring name;
        if (c >= M_APP) {
            const OpenApp& a = apps[c - M_APP]; name = a.name;
            p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, a.pid); if (!p) return;
        }
        forgetApp(); g_minutes = minutes; g_app = p; g_appName = name;
        if (!g_on) setOn(true); else if (minutes) g_since = GetTickCount64();
        refresh();
    }
}
static int popup(HMENU m, POINT p, UINT flags) {
    SetForegroundWindow(g_wnd);
    int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | flags | (T().rtl ? TPM_LAYOUTRTL : 0), p.x, p.y, 0, g_wnd, nullptr);
    PostMessageW(g_wnd, WM_NULL, 0, 0); DestroyMenu(m); return c;
}
static void stopMenu() {
    std::vector<OpenApp> apps; HMENU m = CreatePopupMenu(); fillStopMenu(m, apps);
    RectF r = itemRect(STOP); POINT p = { (LONG)S(T().rtl ? r.X : r.X + r.Width), (LONG)S(r.Y + r.Height) }; ClientToScreen(g_wnd, &p);
    command(popup(m, p, T().rtl ? TPM_LEFTALIGN : TPM_RIGHTALIGN), apps);
}
static void trayMenu() {
    std::vector<OpenApp> apps; HMENU m = CreatePopupMenu(), s = CreatePopupMenu(); fillStopMenu(s, apps);
    AppendMenuW(m, MF_STRING, M_TOGGLE, g_on ? T().mTurnOff : T().mTurnOn);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)s, T().stop);
    AppendMenuW(m, MF_STRING | (g_screen ? MF_CHECKED : 0), SCREEN, T().screen);
    AppendMenuW(m, MF_STRING, LANG, T().otherLang);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, M_OPEN, T().mOpen); AppendMenuW(m, MF_STRING, M_QUIT, T().mQuit);
    POINT p; GetCursorPos(&p); command(popup(m, p, 0), apps);
}
static void act(Item i) {
    switch (i) {
    case EYE: setOn(!g_on); break;
    case LANG: g_lang = g_lang == EN ? AR : EN; regSet(L"Language", g_lang); tray(NIM_MODIFY); g_hot = NONE; break;
    case STOP: stopMenu(); break;
    case SCREEN: g_screen = !g_screen; regSet(L"KeepScreenOn", g_screen); apply(); tray(NIM_MODIFY); break;
    case LID: g_lid = !g_lid; regSet(L"LidClosed", g_lid); apply(); break;
    case BATTERY: g_battStop = !g_battStop; regSet(L"StopOnLowBattery", g_battStop); break;
    case AUTOSTART: writeAutostart(!g_autostart); break;
    default: break;
    }
    refresh();
}
static void tick() {
    bool b = onBattery(), changed = b != g_onBatt; g_onBatt = b;
    if (g_on) {
        if (g_app && WaitForSingleObject(g_app, 0) == WAIT_OBJECT_0) setOn(false, T().nAppClosed);
        else if (!g_app && g_minutes && secondsOn() >= (ULONGLONG)g_minutes * 60) setOn(false, T().nTimeUp);
        else if (g_battStop && batteryLow()) setOn(false, T().nBattery);
    }
    if ((g_on || changed) && IsWindowVisible(g_wnd)) refresh();
}

// ---------- window ----------
static std::vector<Item> focusOrder() { std::vector<Item> v = { EYE }; v.insert(v.end(), g_rows.begin(), g_rows.end()); v.push_back(LANG); return v; }
static Item hit(LPARAM l) {
    float x = GET_X_LPARAM(l) / g_scale, y = GET_Y_LPARAM(l) / g_scale;
    if ((x - EX) * (x - EX) + (y - EY) * (y - EY) <= R * R) return EYE;
    for (Item i : focusOrder()) if (i != EYE && itemRect(i).Contains(x, y)) return i;
    return NONE;
}
static const DWORD STYLE = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
static void place(UINT dpi, const POINT* at) {
    MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTONEAREST), &mi);
    RECT f = {}; AdjustWindowRectExForDpi(&f, STYLE, FALSE, 0, dpi);
    int fw = f.right - f.left, fh = f.bottom - f.top, wa = mi.rcWork.bottom - mi.rcWork.top;
    g_scale = min(dpi / 96.f, (wa - fh) / winH());                 // shrink to fit small laptop screens
    int w = (int)(S(W) + .5f) + fw, h = (int)(S(winH()) + .5f) + fh;
    int x = at ? at->x : (mi.rcWork.left + mi.rcWork.right - w) / 2, y = at ? at->y : mi.rcWork.top + (wa - h) / 2;
    SetWindowPos(g_wnd, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE); refresh();
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (g_taskbarMsg && m == g_taskbarMsg) { tray(NIM_ADD); return 0; }    // Explorer restarted
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r);
        if (r.right > 0 && r.bottom > 0) paint(dc, r.right, r.bottom);
        EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_TIMER:
        if (w == T_TICK) { tick(); return 0; }
        g_eye += g_on ? .09f : -.09f;
        if (g_eye >= 1 || g_eye <= 0) { g_eye = g_on ? 1.f : 0.f; KillTimer(h, T_ANIM); }
        refresh(); return 0;
    case WM_MOUSEMOVE: {
        Item i = hit(l); if (i != g_hot) { g_hot = i; refresh(); }
        TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: g_hot = NONE; refresh(); return 0;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(nullptr, g_hot ? IDC_HAND : IDC_ARROW)); return TRUE; } break;
    case WM_LBUTTONDOWN: g_down = hit(l); g_focusVis = false; if (g_down) { g_focus = g_down; SetCapture(h); } refresh(); return 0;
    case WM_LBUTTONUP: { Item d = g_down; g_down = NONE; ReleaseCapture(); if (d && d == hit(l)) act(d); refresh(); return 0; }
    case WM_CAPTURECHANGED: g_down = NONE; refresh(); return 0;
    case WM_KEYDOWN:
        if (w == VK_TAB) {
            auto v = focusOrder(); int n = (int)v.size(), k = 0; while (k < n - 1 && v[k] != g_focus) k++;
            if (g_focusVis) k = (k + (GetKeyState(VK_SHIFT) < 0 ? n - 1 : 1)) % n;
            g_focus = v[k]; g_focusVis = true; refresh();
        } else if ((w == VK_SPACE || w == VK_RETURN) && !(l & (1 << 30))) act(g_focus);
        return 0;
    case WM_DPICHANGED: { RECT* r = (RECT*)l; POINT p = { r->left, r->top }; place(HIWORD(w), &p); return 0; }
    case WM_TRAY: if (l == WM_LBUTTONUP) showWnd(); else if (l == WM_RBUTTONUP) trayMenu(); return 0;
    case WM_CLOSE:
        if (!g_on) { DestroyWindow(h); return 0; }
        ShowWindow(h, SW_HIDE);
        if (!g_toldTray) { g_toldTray = true; tray(NIM_MODIFY, T().nHidden); }
        return 0;
    case WM_ENDSESSION: if (w) lidRestore(); return 0;             // sign-out or shutdown: WM_DESTROY may never come
    case WM_DESTROY: g_on = false; forgetApp(); keepAwake(false, false); lidRestore(); tray(NIM_DELETE); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR cmd, int) {
    // Take DLLs from System32 only, never from the folder Sahran.exe happens to sit in (see CMakeLists.txt).
    if (!SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)) return 1;
    bool startHidden = wcsstr(cmd, L"--tray") != nullptr;
    CreateMutexW(nullptr, FALSE, L"Local\\SahranSingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {                  // already running: bring it forward
        HWND o = FindWindowW(CLS, nullptr);
        if (o && !startHidden) { DWORD pid; GetWindowThreadProcessId(o, &pid); AllowSetForegroundWindow(pid); PostMessageW(o, WM_TRAY, 0, WM_LBUTTONUP); }
        return 0;
    }
    GdiplusStartupInput gi; ULONG_PTR tok; GdiplusStartup(&tok, &gi, nullptr);
    lidRestore();                                                  // in case the last run ended abruptly

    g_lang = (Lang)regGet(L"Language", PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ARABIC ? AR : EN);
    if (g_lang < 0 || g_lang >= LANG_COUNT) g_lang = EN;
    g_screen = regGet(L"KeepScreenOn", 0) != 0; g_lid = hasLid() && regGet(L"LidClosed", 0); g_battStop = regGet(L"StopOnLowBattery", 1) != 0;
    g_autostart = readAutostart(); if (g_autostart) writeAutostart(true);    // keeps the path right if the exe was moved
    g_rows = { STOP, SCREEN }; if (hasLid()) g_rows.push_back(LID); if (hasBattery()) g_rows.push_back(BATTERY); g_rows.push_back(AUTOSTART);

    WNDCLASSEXW wc = { sizeof wc }; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = CLS;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    RegisterClassExW(&wc);
    g_taskbarMsg = RegisterWindowMessageW(L"TaskbarCreated");
    g_icoOn = makeIcon(true); g_icoOff = makeIcon(false); g_onBatt = onBattery();
    g_wnd = CreateWindowExW(0, CLS, APP, STYLE, CW_USEDEFAULT, CW_USEDEFAULT, 360, 600, nullptr, nullptr, inst, nullptr);
    if (!g_wnd) return 1;
    UINT dpi = GetDpiForWindow(g_wnd); place(dpi ? dpi : 96, nullptr);
    BOOL dark = TRUE; DwmSetWindowAttribute(g_wnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
    tray(NIM_ADD); setOn(true);                                    // opening the app switches it on
    SetTimer(g_wnd, T_TICK, 1000, nullptr);
    if (!startHidden) { ShowWindow(g_wnd, SW_SHOWNORMAL); SetForegroundWindow(g_wnd); }

    MSG msg; while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    GdiplusShutdown(tok); return 0;
}
