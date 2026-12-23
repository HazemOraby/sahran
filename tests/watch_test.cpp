// Starts a copy of itself as the "watched app" and checks what AppWatch makes of it.
#include <algorithm>
using std::min;
#include "../src/appwatch.h"
#include "../src/signals.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int failed = 0;
static void check(const char* what, bool ok) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); fflush(stdout); if (!ok) failed++; }

// The watched app: 8 s of calculating, 8 s of slow writing, then idle. Its window hides (as if to the tray) at 40 s, but it keeps running.
static int app() {
    WNDCLASSW c = {}; c.lpfnWndProc = DefWindowProcW; c.lpszClassName = L"W"; c.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&c);
    HWND w = CreateWindowW(L"W", L"Watched app", WS_OVERLAPPEDWINDOW, 0, 0, 200, 100, nullptr, nullptr, c.hInstance, nullptr); ShowWindow(w, SW_SHOW);
    ULONGLONG t0 = GetTickCount64(); static char buf[20480];
    HANDLE f = CreateFileW(L"watched.tmp", GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    for (;;) {
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        ULONGLONG t = GetTickCount64() - t0; DWORD n;
        if (t < 8000) continue;
        if (t < 16000) { WriteFile(f, buf, sizeof buf, &n, nullptr); Sleep(100); continue; }
        if (t > 40000) ShowWindow(w, SW_HIDE);
        if (t > 60000) return 0;
        Sleep(200);
    }
}
static void put(const wchar_t* n, const char* s) { DWORD k; HANDLE f = CreateFileW(n, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr); WriteFile(f, s, lstrlenA(s), &k, nullptr); CloseHandle(f); }
static void downloads() {
    CreateDirectoryW(L"dl", nullptr); put(L"dl\\old.crdownload", "x");
    HANDLE f = CreateFileW(L"dl\\old.crdownload", FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr); FILETIME t = { 0, 30000000 }; SetFileTime(f, nullptr, nullptr, &t); CloseHandle(f);
    DownloadWatch w(L"dl"); w.sample(); Sleep(50); w.sample(); check("an abandoned download is ignored", !w.seen() && !w.left());
    put(L"dl\\a.zip.crdownload", "1"); put(L"dl\\b.iso.part", "1"); w.sample(); check("two downloads are counted", w.left() == 2);
    HANDLE a = CreateFileW(L"dl\\a.zip.crdownload", GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); w.sample(); check("a file the browser holds open still counts", w.left() == 2); CloseHandle(a);
    MoveFileW(L"dl\\a.zip.crdownload", L"dl\\a.zip"); w.sample(); check("one finished, one left", w.left() == 1 && !w.doneSeconds());
    MoveFileW(L"dl\\b.iso.part", L"dl\\b.iso"); w.sample(); Sleep(2100); w.sample(); check("all finished", !w.left() && w.doneSeconds() >= 2);
    put(L"dl\\c.crdownload", "1"); w.sample(); check("a new one starts the wait again", w.left() == 1 && !w.doneSeconds());
    for (auto n : { L"dl\\old.crdownload", L"dl\\a.zip", L"dl\\b.iso", L"dl\\c.crdownload" }) DeleteFileW(n);
    RemoveDirectoryW(L"dl");
    AgentWatch g; check("no agent heard from", g.idleSeconds() == -1); g.event(true, 1); g.event(true, 2); g.event(false, 1); check("one of two agents still working", g.working() == 1 && g.idleSeconds() == -1);
    g.event(false, 2); Sleep(1100); check("both finished", g.idleSeconds() >= 1); g.event(true, 1); check("a new turn starts the wait again", g.idleSeconds() == -1);
}
// Runs this program again the way an agent runs a hook, with JSON on its standard input, and returns what it read.
static DWORD hook(const char* json) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, nullptr, TRUE }; HANDLE r, w; CreatePipe(&r, &w, &sa, 0); SetHandleInformation(w, HANDLE_FLAG_INHERIT, 0);
    wchar_t self[1024]; GetModuleFileNameW(nullptr, self, 1024); wchar_t cmd[] = L"x session"; STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; DWORD code = 0, n;
    si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = r; si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE); si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    if (!CreateProcessW(self, cmd, nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) return 0;
    CloseHandle(r); WriteFile(w, json, lstrlenA(json), &n, nullptr); CloseHandle(w);
    WaitForSingleObject(pi.hProcess, 10000); GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return code;
}
// watch_test probe claude.exe 60: what does this app use, second by second?
static int probe(const char* exe, int secs) {
    AppWatch w(std::wstring(exe, exe + strlen(exe)));
    for (int i = 0; i <= secs; i++) { w.sample(); if (i % 10 == 0) { printf("%3d s  running=%d  cpu=%.1f%%  io=%.0f KB/s  quiet=%d s  no window=%d s\n", i, w.running(), w.cpu() * 100, w.io() / 1024, w.quietSeconds(), w.closedSeconds()); fflush(stdout); } Sleep(1000); }
    return 0;
}
int main(int argc, char** argv) {
    if (argc > 3 && !strcmp(argv[1], "probe")) return probe(argv[2], atoi(argv[3]));
    if (argc > 1 && !strcmp(argv[1], "session")) { HookInput i = readHookInput(); return (int)(i.session ^ (i.background ? 0x40000000 : 0)); }
    if (argc > 1 && !strcmp(argv[1], "app")) return app();
    downloads();
    DWORD a = hook("{\"session_id\":\"abc\",\"cwd\":\"x\"}"), b = hook("{\"cwd\":\"x\", \"session_id\" : \"def\"}"); check("two sessions are told apart", a && b && a != b);
    check("the same session is recognised", a == hook("{\"session_id\":\"abc\"}")); check("no session is fine", hook("{}") == 0);
    check("tasks left running are noticed", hook("{\"background_tasks\": [ {\"id\":\"1\"}]}") == 0x40000000 && hook("{\"background_tasks\": [ ]}") == 0);
    check("the same words in a message are not", hook("{\"last_assistant_message\":\"\\\"background_tasks\\\":[1]\"}") == 0);
    wchar_t self[1024]; GetModuleFileNameW(nullptr, self, 1024); CopyFileW(self, L"watched_app.exe", FALSE);
    wchar_t cmd[] = L"watched_app.exe app"; STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi;
    if (!CreateProcessW(L"watched_app.exe", cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return 2;
    AppWatch w(L"WATCHED_APP.EXE", 2); ULONGLONG t0 = GetTickCount64();
    auto until = [&](int s) { while (GetTickCount64() - t0 < s * 1000ull) { Sleep(1000); w.sample(); } };
    until(7);  check("calculating counts as working", w.running() && !w.quietSeconds());
    until(15); check("slow writing counts as working", !w.quietSeconds());
    until(38); check("idle is noticed", w.quietSeconds() >= 8); printf("      quiet for %d s\n", w.quietSeconds());
    check("an idle app with a window is not closed", !w.closedSeconds());
    until(50); check("hidden in the tray counts as closed", w.running() && w.closedSeconds() >= 5);
    until(64); check("exit is noticed", !w.running());
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    printf(failed ? "%d failed\n" : "all passed\n", failed); return failed != 0;
}
