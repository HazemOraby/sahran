// Stands in for an app with unsaved work: notes that Windows asked to shut down, and says no.
#include <windows.h>
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_QUERYENDSESSION) { CloseHandle(CreateFileW(L"SHUTDOWN_WAS_ASKED.txt", GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr)); return FALSE; }
    return DefWindowProcW(h, m, w, l);
}
int main() {
    WNDCLASSW c = {}; c.lpfnWndProc = proc; c.lpszClassName = L"Guard"; c.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&c);
    HWND h = CreateWindowW(L"Guard", L"Unsaved work", WS_OVERLAPPEDWINDOW, 0, 0, 200, 100, nullptr, nullptr, c.hInstance, nullptr);
    ShowWindow(h, SW_SHOW); ShutdownBlockReasonCreate(h, L"Unsaved work"); SetProcessShutdownParameters(0x4FF, 0);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
}
