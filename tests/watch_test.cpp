// Starts a copy of itself as the "watched app" and checks what AppWatch makes of it.
#include "../src/appwatch.h"
#include <cstdio>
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
int main(int argc, char** argv) {
    if (argc > 1 && !strcmp(argv[1], "app")) return app();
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
