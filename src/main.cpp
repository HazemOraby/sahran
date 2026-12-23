// Sahran - keeps a Windows PC awake while it is switched on.
// SPDX-License-Identifier: MIT
#define NOMINMAX
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <usp10.h>
#include <dwmapi.h>
#include <algorithm>
#include <string>
#include <vector>
using std::min; using std::max;
#include <gdiplus.h>
#include "power.h"
#include "appwatch.h"
#include "signals.h"
#include "strings.h"
using namespace Gdiplus;

static const wchar_t* APP = L"Sahran";
static const wchar_t* CLS = L"SahranWnd";
static const wchar_t* RUN_KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

enum { WM_TRAY = WM_APP + 1, WM_AGENT = WM_APP + 2, T_TICK = 1, T_ANIM = 2 };
enum { M_TOGGLE = 10, M_OPEN, M_QUIT, M_MANUAL, M_DOWNLOADS = 50, M_AGENT, M_CONNECT = 60, M_HISTORY, M_TIME = 100, M_APP = 200, M_QUIET = 300, M_THEN = 400 };
enum Item { NONE, EYE, LANG, STOP, THEN, SCREEN, LID, BATTERY, AUTOSTART, HISTORY };
static const int DURATIONS[7] = { 1, 30, 60, 120, 240, 480, 720 };    // minutes
static const int QUIET_NEED = 5 * 60, CLOSED_NEED = 5, COUNTDOWN = 60, SLEPT = 30,
                 DOWNLOADS_NEED = 30, AGENT_NEED = 2 * 60;      // seconds
enum Wait { NO_WAIT, APP_CLOSES, APP_FINISHES, DOWNLOADS, AGENT };
enum Then { LET_SLEEP, SLEEP_NOW, SHUT_DOWN };

// Layout, in 96-dpi units
static const float W = 360, EX = 180, EY = 142, R = 84, ROWS_Y = 342, ROW_H = 44, PAD = 20;

static HWND g_wnd;
static bool g_on, g_fail, g_screen, g_lid, g_battStop, g_autostart, g_onBatt, g_toldTray, g_focusVis;
static Lang g_lang;
static Item g_hot, g_down, g_focus = EYE;
static std::vector<Item> g_rows;
static ULONGLONG g_since; static int g_minutes;                    // g_minutes 0 = no time limit
static DownloadWatch g_downloads; static AgentWatch g_agent; static std::wstring g_lastStop;
static Wait g_wait; static AppWatch g_app; static std::wstring g_appName;   // app we are waiting for
static bool g_battArmed;                                            // charge has been above 20% since turning on
static Then g_then;                                                 // never saved, so a shutdown is always a fresh choice
static ULONGLONG g_countFrom; static std::wstring g_countWhy;        // countdown before sleep or shutdown; 0 = none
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
    // The direction marks keep mixed lines such as "لما Claude يقفل" in the right order.
    std::wstring marked = rtl ? L"\u202B" + std::wstring(s) + L"\u202C" : s; s = marked.c_str(); n = (int)marked.size();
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
    if (g_wait == DOWNLOADS) return T().stopDownloads;
    if (g_wait == AGENT) return T().stopAgent;
    if (g_wait) { wchar_t b[300]; wsprintfW(b, g_wait == APP_CLOSES ? T().stopApp : T().stopQuiet, g_appName.c_str()); return b; }
    for (int i = 0; i < 7; i++) if (g_minutes == DURATIONS[i]) return T().durations[i];
    return T().stopManual;
}
static int countLeft() { return max(0, COUNTDOWN - (int)((GetTickCount64() - g_countFrom) / 1000)); }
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

        wchar_t head[100]; lstrcpynW(head, g_fail ? t.failed : g_on ? t.on : t.off, 100);
        if (g_countFrom) wsprintfW(head, g_then == SHUT_DOWN ? t.countShut : t.countSleep, countLeft());
        text(g, head, 24, true, INK, 10, 238, W - 20, 38, CENTER);
        const wchar_t* hint = g_countFrom ? t.hintCancel : g_fail ? t.hintRetry : !g_on ? t.hintOff : g_onBatt ? t.hintBattery : t.hintOn;
        if (g_on) {
            int s = (int)secondsOn(); wchar_t b[200];
            if (g_countFrom) lstrcpynW(b, g_countWhy.c_str(), 200);
            else if (g_wait == APP_FINISHES) {
                int q = g_app.quietSeconds();
                if (q) wsprintfW(b, t.appQuiet, g_appName.c_str(), q / 60, q % 60);
                else wsprintfW(b, !g_app.settled() ? t.appChecking : t.appWorking, g_appName.c_str());
            }
            else if (g_wait == APP_CLOSES) wsprintfW(b, t.appOpen, g_appName.c_str());
            else if (g_wait == DOWNLOADS) {
                if (g_downloads.left()) wsprintfW(b, t.downloadsLeft, g_downloads.left()); else lstrcpynW(b, g_downloads.seen() ? t.downloadsDone : t.downloadsNone, 200);
            }
            else if (g_wait == AGENT) {
                int q = g_agent.idleSeconds();
                if (g_agent.working()) wsprintfW(b, t.agentWorking, g_agent.working()); else if (q >= 0) wsprintfW(b, t.agentDone, max(0, AGENT_NEED - q)); else lstrcpynW(b, t.agentNone, 200);
            }
            else if (g_minutes) { s = max(0, g_minutes * 60 - s); wsprintfW(b, t.timeLeft, s / 3600, s / 60 % 60, s % 60); }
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
            if (i == STOP || i == THEN || i == HISTORY) {
                bool idle = i == HISTORY || (i == THEN && !g_wait && !g_minutes);          // nothing will trigger it yet
                text(g, i == STOP ? t.stop : i == THEN ? t.then : t.last, 15, false, INK, mx(PAD + 14, 70), r.Y, 70, r.Height, START);
                text(g, i == STOP ? stopValue().c_str() : i == THEN ? t.thenOptions[g_then] : g_lastStop.c_str(), 15, false, idle ? DIM : AMBER, mx(PAD + 84, 204), r.Y, 204, r.Height, END);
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
static void forgetApp() { g_wait = NO_WAIT; g_app = AppWatch(); g_appName.clear(); }
static void endCountdown() {
    if (!g_countFrom) return;
    g_countFrom = 0; SetWindowPos(g_wnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

static void apply() {
    g_fail = !keepAwake(g_on, g_screen);
    if (g_fail) { g_on = false; keepAwake(false, false); }
    if (g_on && g_lid) { if (!lidIgnore()) { g_lid = false; regSet(L"LidClosed", 0); tray(NIM_MODIFY, T().nLidFailed); } }
    else lidRestore();
}
static void setOn(bool on, const wchar_t* why = nullptr) {
    endCountdown(); g_on = on; g_since = GetTickCount64(); g_battArmed = !batteryLow();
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

// ---------- history ----------
static std::wstring knownFolder(const GUID& id) { PWSTR p = nullptr; std::wstring s; if (SHGetKnownFolderPath(id, 0, nullptr, &p) == S_OK) s = p; CoTaskMemFree(p); return s; }
static const GUID LOCAL_APPDATA = { 0xF1B32785, 0x6FBA, 0x4FCF, { 0x9D, 0x55, 0x7B, 0x8E, 0x7F, 0x15, 0x70, 0x91 } };
static const GUID DOWNLOADS_DIR = { 0x374DE290, 0x123F, 0x4565, { 0x91, 0x64, 0x39, 0xC4, 0x92, 0x5E, 0x46, 0x7B } };
static std::wstring historyFile() { std::wstring d = knownFolder(LOCAL_APPDATA) + L"\\Sahran"; CreateDirectoryW(d.c_str(), nullptr); return d + L"\\history.txt"; }
static std::string utf8(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
static void addHistoryRow();
static void remember(const std::wstring& why, Then then) {
    SYSTEMTIME t; GetLocalTime(&t); wchar_t b[400];
    wsprintfW(b, L"%02d:%02d  %s", t.wHour, t.wMinute, why.c_str()); g_lastStop = b;
    RegSetKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"LastStop", REG_SZ, b, (lstrlenW(b) + 1) * 2);
    wsprintfW(b, L"%04d-%02d-%02d %02d:%02d  %s  >  %s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, why.c_str(), T().thenOptions[then]);
    HANDLE f = CreateFileW(historyFile().c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER sz = {}; GetFileSizeEx(f, &sz); DWORD n; std::string s = utf8(b);
    if (sz.QuadPart > 200000) { SetEndOfFile(f); sz.QuadPart = 0; }        // start over rather than grow for ever
    if (!sz.QuadPart) s = "\xEF\xBB\xBF" + s;
    SetFilePointer(f, 0, nullptr, FILE_END); WriteFile(f, s.data(), (DWORD)s.size(), &n, nullptr); CloseHandle(f);
    addHistoryRow();
}
static void openHistory() {
    wchar_t w[MAX_PATH]; GetWindowsDirectoryW(w, MAX_PATH);
    ShellExecuteW(g_wnd, nullptr, (std::wstring(w) + L"\\notepad.exe").c_str(), (L"\"" + historyFile() + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
}

// The wait is over: stop, or give the user a minute to call off the sleep or shutdown.
static void finish(const wchar_t* why) {
    remember(why, g_then);
    if (g_then == LET_SLEEP) { setOn(false, why); return; }
    g_countWhy = why; g_countFrom = GetTickCount64(); showWnd(); MessageBeep(MB_ICONEXCLAMATION);
    SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
}
static void cancelCountdown() { endCountdown(); forgetApp(); g_minutes = 0; g_since = GetTickCount64(); refresh(); }   // stays on
static void runThen() {
    bool shut = g_then == SHUT_DOWN; g_minutes = 0; g_then = LET_SLEEP; setOn(false);
    if (shut && shutDown()) return;
    if (!sleepNow(g_wnd)) tray(NIM_MODIFY, T().nThenFailed);           // a refused shutdown falls back to sleep: nothing is lost
}

// ---------- menus ----------
#include "menu.h"
struct OpenApp { std::wstring exe, name, title, path; };
// The name people know it by ("Google Chrome"), from the program's own version info; else its file name.
static std::wstring niceName(const std::wstring& path, const std::wstring& exe) {
    DWORD n = GetFileVersionInfoSizeW(path.c_str(), nullptr); std::vector<BYTE> d(n); struct { WORD lang, page; }* tr; wchar_t* v; UINT len;
    if (n && GetFileVersionInfoW(path.c_str(), 0, n, d.data()) && VerQueryValueW(d.data(), L"\\VarFileInfo\\Translation", (void**)&tr, &len) && len >= 4) {
        wchar_t key[64]; wsprintfW(key, L"\\StringFileInfo\\%04x%04x\\FileDescription", tr->lang, tr->page);
        if (VerQueryValueW(d.data(), key, (void**)&v, &len) && len > 1) { std::wstring s(v, wcsnlen(v, len)); if (!s.empty() && s.size() <= 28) return s; }
    }
    std::wstring s = exe.substr(0, exe.find_last_of(L'.')); if (s.size() > 28) s.resize(28);
    return s;
}
static BOOL CALLBACK collectApps(HWND h, LPARAM l) {
    auto& v = *(std::vector<OpenApp>*)l; wchar_t title[80]; DWORD pid = 0; BOOL cloaked = FALSE;
    if (!isAppWindow(h) || !GetWindowTextW(h, title, 80)) return TRUE;
    DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked); if (cloaked == 1) return TRUE;   // 2 = on another desktop, still open
    GetWindowThreadProcessId(h, &pid); if (pid == GetCurrentProcessId()) return TRUE;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) return TRUE;
    wchar_t buf[1024]; DWORD n = 1024; BOOL ok = QueryFullProcessImageNameW(p, 0, buf, &n); CloseHandle(p); if (!ok) return TRUE;
    std::wstring path(buf, n), exe = path.substr(path.find_last_of(L'\\') + 1);
    // These host other programs' windows, so they say nothing about any one app.
    for (const wchar_t* x : { L"explorer.exe", L"ApplicationFrameHost.exe", L"TextInputHost.exe" }) if (!lstrcmpiW(exe.c_str(), x)) return TRUE;
    for (auto& a : v) if (!lstrcmpiW(a.exe.c_str(), exe.c_str())) return TRUE;
    v.push_back({ exe, niceName(path, exe), title, path }); return v.size() < 40;
}
static HMENU appMenu(const std::vector<OpenApp>& apps, int base, Wait kind) {
    HMENU sub = CreatePopupMenu();
    for (size_t i = 0; i < apps.size(); i++) {
        HICON icon = nullptr; ExtractIconExW(apps[i].path.c_str(), 0, &icon, nullptr, 1);
        bool on = g_wait == kind && !lstrcmpiW(apps[i].exe.c_str(), g_app.exe().c_str());
        menuAdd(sub, base + (UINT)i, apps[i].name.c_str(), G_WINDOW, on, apps[i].name == apps[i].title ? L"" : apps[i].title.c_str(), nullptr, icon);
    }
    if (apps.empty()) menuAdd(sub, 0, T().noApps, G_NONE, false, L"", nullptr, nullptr, true);
    return sub;
}
static void fillStopMenu(HMENU m, std::vector<OpenApp>& apps) {
    const Strings& t = T(); EnumWindows(collectApps, (LPARAM)&apps);
    HMENU times = CreatePopupMenu(); bool timed = !g_wait && g_minutes;
    for (int i = 0; i < 7; i++) menuAdd(times, M_TIME + i, t.durations[i], G_CLOCK, timed && g_minutes == DURATIONS[i]);
    menuAdd(m, M_MANUAL, t.stopManual, G_EYE, !g_minutes && !g_wait);
    menuLine(m);
    menuAdd(m, M_DOWNLOADS, t.stopDownloads, G_DOWNLOAD, g_wait == DOWNLOADS);
    menuAdd(m, M_AGENT, t.stopAgent, G_AGENT, g_wait == AGENT, t.agentSub);
    menuAdd(m, 0, t.stopQuietMenu, G_PULSE, g_wait == APP_FINISHES, t.quietSub, appMenu(apps, M_QUIET, APP_FINISHES));
    menuAdd(m, 0, t.stopAppMenu, G_WINDOW, g_wait == APP_CLOSES, t.closeSub, appMenu(apps, M_APP, APP_CLOSES));
    menuAdd(m, 0, t.stopTime, G_CLOCK, timed, L"", times);
    menuLine(m);
    menuAdd(m, M_CONNECT, t.connect, G_LINK);
}
static HMENU thenMenu() {
    HMENU m = CreatePopupMenu(); const Glyph k[3] = { G_MOON, G_SLEEP, G_POWER };
    for (int i = 0; i < 3; i++) menuAdd(m, M_THEN + i, T().thenOptions[i], k[i], g_then == i);
    return m;
}
static void copyText(const std::wstring& s) {
    if (!OpenClipboard(g_wnd)) return;
    EmptyClipboard(); HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * 2);
    if (h) { memcpy(GlobalLock(h), s.c_str(), (s.size() + 1) * 2); GlobalUnlock(h); if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h); }
    CloseClipboard();
}
// Agents can edit their own settings, so hand them the request instead of touching their files from here.
static void connectAgent() {
    std::wstring p = exePath(), esc, s = AGENT_PROMPT; for (wchar_t c : p) { if (c == L'\\') esc += c; esc += c; }
    for (size_t k; (k = s.find(L"{JSONPATH}")) != std::wstring::npos;) s.replace(k, 10, esc);
    copyText(s); MessageBoxW(g_wnd, T().connectHelp, APP, MB_OK | MB_ICONINFORMATION | (T().rtl ? MB_RTLREADING | MB_RIGHT : 0));
}
static void act(Item i);
static void command(int c, const std::vector<OpenApp>& apps) {
    if (c == M_TOGGLE) setOn(!g_on);
    else if (c == M_OPEN) showWnd();
    else if (c == M_QUIT) DestroyWindow(g_wnd);
    else if (c > 0 && c < M_MANUAL) act((Item)c);
    else if (c == M_CONNECT) connectAgent();
    else if (c == M_HISTORY) openHistory();
    else if (c >= M_THEN) { endCountdown(); g_then = (Then)(c - M_THEN); refresh(); }
    else if (c >= M_MANUAL) {
        // Choosing when to stop also starts it: the wait begins now.
        endCountdown(); forgetApp(); g_minutes = c >= M_TIME && c < M_TIME + 7 ? DURATIONS[c - M_TIME] : 0;
        if (c >= M_APP) {
            const OpenApp& a = apps[c - (c >= M_QUIET ? M_QUIET : M_APP)];
            g_wait = c >= M_QUIET ? APP_FINISHES : APP_CLOSES; g_app = AppWatch(a.exe); g_appName = a.name; g_app.sample();
        }
        if (c == M_DOWNLOADS) { g_wait = DOWNLOADS; g_downloads = DownloadWatch(knownFolder(DOWNLOADS_DIR)); g_downloads.sample(); }
        if (c == M_AGENT) { g_wait = AGENT; g_agent.forgetIdle(); if (!regGet(L"AgentSeen", 0)) connectAgent(); }
        if (!g_on) setOn(true); else if (g_minutes) g_since = GetTickCount64();
        refresh();
    }
}
static int popup(HMENU m, POINT p, UINT flags) {
    SetForegroundWindow(g_wnd); menuPaintBack(m);
    int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | flags | (T().rtl ? TPM_LAYOUTRTL : 0), p.x, p.y, 0, g_wnd, nullptr);
    PostMessageW(g_wnd, WM_NULL, 0, 0); DestroyMenu(m); menuClear(); return c;
}
static void rowMenu(Item row) {
    std::vector<OpenApp> apps; HMENU m;
    if (row == STOP) { m = CreatePopupMenu(); fillStopMenu(m, apps); } else m = thenMenu();
    RectF r = itemRect(row); POINT p = { (LONG)S(T().rtl ? r.X : r.X + r.Width), (LONG)S(r.Y + r.Height) }; ClientToScreen(g_wnd, &p);
    command(popup(m, p, T().rtl ? TPM_LEFTALIGN : TPM_RIGHTALIGN), apps);
}
static void trayMenu() {
    std::vector<OpenApp> apps; HMENU m = CreatePopupMenu(), s = CreatePopupMenu(); fillStopMenu(s, apps);
    const Strings& t = T();
    menuAdd(m, M_TOGGLE, g_on ? t.mTurnOff : t.mTurnOn, g_on ? G_SLEEP : G_EYE);
    menuAdd(m, 0, t.stop, G_CLOCK, false, stopValue().c_str(), s);
    menuAdd(m, 0, t.then, G_MOON, false, t.thenOptions[g_then], thenMenu());
    menuAdd(m, SCREEN, t.screen, G_SCREEN, g_screen);
    menuLine(m);
    menuAdd(m, LANG, t.otherLang, G_LANG);
    if (!g_lastStop.empty()) menuAdd(m, M_HISTORY, t.mHistory, G_LIST);
    menuAdd(m, M_OPEN, t.mOpen, G_EYE);
    menuAdd(m, M_QUIT, t.mQuit, G_QUIT);
    POINT p; GetCursorPos(&p); command(popup(m, p, 0), apps);
}
static void act(Item i) {
    switch (i) {
    case EYE: if (g_countFrom) cancelCountdown(); else setOn(!g_on); break;
    case LANG: g_lang = g_lang == EN ? AR : EN; regSet(L"Language", g_lang); tray(NIM_MODIFY); g_hot = NONE; break;
    case STOP: case THEN: rowMenu(i); break;
    case SCREEN: g_screen = !g_screen; regSet(L"KeepScreenOn", g_screen); apply(); tray(NIM_MODIFY); break;
    case LID: g_lid = !g_lid; regSet(L"LidClosed", g_lid); apply(); break;
    case BATTERY: g_battStop = !g_battStop; regSet(L"StopOnLowBattery", g_battStop); g_battArmed = true; break;
    case AUTOSTART: writeAutostart(!g_autostart); break;
    case HISTORY: openHistory(); break;
    default: break;
    }
    refresh();
}
static void tick() {
    static ULONGLONG last = 0; ULONGLONG now = GetTickCount64(); bool slept = last && now - last > SLEPT * 1000ull; last = now;
    bool b = onBattery(), changed = b != g_onBatt, low = batteryLow(); g_onBatt = b; if (!low) g_battArmed = true;
    // The PC was asleep anyway (power button, lid). That time must not count as "quiet", and nobody wants a PC that
    // shuts down the moment they wake it: call off any countdown and let an expired timer simply stop.
    if (g_on && slept) {
        if (g_countFrom) cancelCountdown();
        else if (g_wait == DOWNLOADS ? g_downloads.doneSeconds() > 0 : g_wait == AGENT && g_agent.idleSeconds() >= 0) setOn(false);
        else if (g_wait == APP_CLOSES || g_wait == APP_FINISHES) g_app = AppWatch(g_app.exe());
        else if (g_minutes && secondsOn() >= (ULONGLONG)g_minutes * 60) setOn(false, T().nTimeUp);
    }
    if (g_on && g_lid && lidPlanChanged()) { lidRestore(); apply(); }
    if (g_on) {
        if (g_wait == APP_CLOSES || g_wait == APP_FINISHES) g_app.sample();
        if (g_wait == DOWNLOADS) g_downloads.sample();
        if (g_countFrom) { if (!countLeft()) runThen(); }
        else if (g_wait == DOWNLOADS) { if (g_downloads.doneSeconds() >= DOWNLOADS_NEED) finish(T().nDownloads); }
        else if (g_wait == AGENT) { if (g_agent.idleSeconds() >= AGENT_NEED) finish(T().nAgent); }
        else if (g_wait && (g_wait == APP_CLOSES ? g_app.closedSeconds() >= CLOSED_NEED : g_app.quietSeconds() >= QUIET_NEED || !g_app.running())) {
            wchar_t b[200]; wsprintfW(b, g_wait == APP_CLOSES ? T().nAppClosed : T().nAppDone, g_appName.c_str()); finish(b);
        }
        else if (g_minutes && secondsOn() >= (ULONGLONG)g_minutes * 60) finish(T().nTimeUp);
        else if (g_battStop && low && g_battArmed) { remember(T().nBattery, LET_SLEEP); setOn(false, T().nBattery); }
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

static void addHistoryRow() {
    if (!g_rows.empty() && g_rows.back() == HISTORY) return;
    g_rows.push_back(HISTORY); RECT r; GetWindowRect(g_wnd, &r); POINT p = { r.left, r.top }; UINT d = GetDpiForWindow(g_wnd); place(d ? d : 96, &p);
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
    case WM_MEASUREITEM: menuMeasure((MEASUREITEMSTRUCT*)l); return TRUE;
    case WM_DRAWITEM: menuDraw((DRAWITEMSTRUCT*)l); return TRUE;
    case WM_AGENT:
        if (!regGet(L"AgentSeen", 0)) regSet(L"AgentSeen", 1);
        g_agent.event(w != 0, l); if (IsWindowVisible(h)) refresh(); return 0;
    case WM_TRAY: if (l == WM_LBUTTONUP) showWnd(); else if (l == WM_RBUTTONUP) trayMenu(); return 0;
    case WM_CLOSE:
        if (g_countFrom) cancelCountdown();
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
    if (wcsstr(cmd, L"--agent-")) {                                // called by an agent's hook: pass it on and leave
        HWND o = FindWindowW(CLS, nullptr); HookInput in = readHookInput(); DWORD n;
        if (o) PostMessageW(o, WM_AGENT, in.background || wcsstr(cmd, L"--agent-start"), in.session);
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE); if (out && out != INVALID_HANDLE_VALUE) WriteFile(out, "{}\n", 3, &n, nullptr);
        return 0;
    }
    // Sahran.exe --when-closed notepad.exe, or --when-finished blender.exe
    Wait startWait = wcsstr(cmd, L"--when-closed ") ? APP_CLOSES : wcsstr(cmd, L"--when-finished ") ? APP_FINISHES : NO_WAIT; std::wstring startApp;
    if (startWait) { startApp = wcsstr(cmd, startWait == APP_CLOSES ? L"--when-closed " : L"--when-finished "); startApp = startApp.substr(startApp.find(L' ') + 1); startApp = startApp.substr(0, startApp.find(L' ')); }
    if (wcsstr(cmd, L"--when-downloads-finish")) startWait = DOWNLOADS;
    if (wcsstr(cmd, L"--when-agent-finishes")) startWait = AGENT;
    if (const wchar_t* p = wcsstr(cmd, L"--minutes ")) g_minutes = max(0, min(720, _wtoi(p + 10)));
    g_then = wcsstr(cmd, L"--then sleep") ? SLEEP_NOW : wcsstr(cmd, L"--then shutdown") ? SHUT_DOWN : LET_SLEEP;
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
    g_rows = { STOP, THEN, SCREEN }; if (hasLid()) g_rows.push_back(LID); if (hasBattery()) g_rows.push_back(BATTERY); g_rows.push_back(AUTOSTART);
    wchar_t ls[400]; DWORD lz = sizeof ls;
    if (RegGetValueW(HKEY_CURRENT_USER, REG_KEY, L"LastStop", RRF_RT_REG_SZ, nullptr, ls, &lz) == ERROR_SUCCESS) { g_lastStop = ls; g_rows.push_back(HISTORY); }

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
    tray(NIM_ADD); setOn(!startHidden);                            // opening it switches it on; starting with Windows does not
    if (startWait == DOWNLOADS) { g_wait = DOWNLOADS; g_downloads = DownloadWatch(knownFolder(DOWNLOADS_DIR)); g_downloads.sample(); }
    if (startWait == AGENT) g_wait = AGENT;
    if (startWait && !startApp.empty()) { g_wait = startWait; g_app = AppWatch(startApp); g_appName = startApp.substr(0, std::min<size_t>(28, startApp.find_last_of(L'.'))); g_app.sample(); }
    SetTimer(g_wnd, T_TICK, 1000, nullptr);
    if (!startHidden) { ShowWindow(g_wnd, SW_SHOWNORMAL); SetForegroundWindow(g_wnd); }

    MSG msg; while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    GdiplusShutdown(tok); return 0;
}
