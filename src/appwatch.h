// Works out when an app the user picked has closed, or has finished working.
#pragma once
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

// A window the user would recognise as "the app is open". Minimised counts; hidden in the tray doesn't.
static bool isAppWindow(HWND h) {
    return IsWindowVisible(h) && !GetWindow(h, GW_OWNER) && !(GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) && GetWindowTextLengthW(h) > 0;
}

using std::min;

class AppWatch {
    struct Use { ULONGLONG cpu, io; };
    std::wstring exe_;                              // file name, such as claude.exe
    std::map<DWORD, Use> last_;
    ULONGLONG firstAt_ = 0, lastAt_ = 0, quietSince_ = 0, goneSince_ = 0;
    double cpu_ = 0.5, io_ = 400 * 1024, settle_ = 20;       // running averages; they start high, so an app is "working" until shown otherwise
    std::set<DWORD> own_, family_;

    static ULONGLONG u64(FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; }
    void findProcesses() {
        own_.clear(); family_.clear();
        HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return;
        std::multimap<DWORD, DWORD> kids; PROCESSENTRY32W e = { sizeof e };
        for (BOOL ok = Process32FirstW(s, &e); ok; ok = Process32NextW(s, &e)) {
            if (!lstrcmpiW(e.szExeFile, exe_.c_str())) own_.insert(e.th32ProcessID);
            kids.insert({ e.th32ParentProcessID, e.th32ProcessID });
        }
        CloseHandle(s);
        std::vector<DWORD> todo(own_.begin(), own_.end());          // include everything the app started, such as build tools
        while (!todo.empty()) {
            DWORD p = todo.back(); todo.pop_back(); if (!p || !family_.insert(p).second) continue;
            auto r = kids.equal_range(p); for (auto i = r.first; i != r.second; ++i) todo.push_back(i->second);
        }
    }
    static BOOL CALLBACK anyWindow(HWND h, LPARAM l) {
        auto* w = (std::pair<std::set<DWORD>*, bool>*)l; DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
        if (w->first->count(pid) && isAppWindow(h)) { w->second = true; return FALSE; }
        return TRUE;
    }
public:
    // Averages below these mean "nothing much is happening"
    static constexpr double QUIET_CPU = 0.05;       // share of one processor core
    static constexpr double QUIET_IO = 40 * 1024;   // bytes a second, disk and network

    AppWatch() {}
    AppWatch(const std::wstring& exe, double settleSeconds = 20) : exe_(exe), settle_(settleSeconds) {}
    const std::wstring& exe() const { return exe_; }

    void sample() {
        findProcesses(); ULONGLONG now = GetTickCount64(); std::map<DWORD, Use> cur; double cpu = 0, io = 0;
        for (DWORD pid : family_) {
            HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) continue;
            FILETIME a, b, k, u; IO_COUNTERS c = {};
            if (GetProcessTimes(p, &a, &b, &k, &u)) {
                GetProcessIoCounters(p, &c);
                Use v = { u64(k) + u64(u), c.ReadTransferCount + c.WriteTransferCount + c.OtherTransferCount }; cur[pid] = v;
                auto o = last_.find(pid); Use base = o != last_.end() ? o->second : lastAt_ ? Use{ 0, 0 } : v;   // a new helper counts in full
                if (v.cpu >= base.cpu) cpu += (double)(v.cpu - base.cpu) / 1e7;
                if (v.io >= base.io) io += (double)(v.io - base.io);
            }
            CloseHandle(p);
        }
        if (lastAt_ && now > lastAt_) {
            double dt = (now - lastAt_) / 1000.0, k = dt / (dt + settle_);
            // Capped at ten times the limit, so that one short burst can't pass for minutes of work.
            cpu_ += (min(cpu / dt, 10 * QUIET_CPU) - cpu_) * k; io_ += (min(io / dt, 10 * QUIET_IO) - io_) * k;
        }
        last_.swap(cur); lastAt_ = now; if (!firstAt_) firstAt_ = now;
        if (cpu_ > QUIET_CPU || io_ > QUIET_IO) quietSince_ = 0; else if (!quietSince_) quietSince_ = now;
        std::pair<std::set<DWORD>*, bool> w(&own_, false); EnumWindows(anyWindow, (LPARAM)&w);
        if (w.second) goneSince_ = 0; else if (!goneSince_) goneSince_ = now;
    }
    bool settled() const { return firstAt_ && GetTickCount64() - firstAt_ > 5000 + (ULONGLONG)(settle_ * 3000); }   // before this it is too early to say
    double cpu() const { return cpu_; }
    double io() const { return io_; }
    bool running() const { return !own_.empty(); }
    int quietSeconds() const { return quietSince_ ? (int)((GetTickCount64() - quietSince_) / 1000) : 0; }
    int closedSeconds() const { return goneSince_ ? (int)((GetTickCount64() - goneSince_) / 1000) : 0; }   // no window left, even if it still runs hidden
};
