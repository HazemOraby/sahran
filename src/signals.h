// Two exact signals that work is done: downloads leaving their temporary file names, and AI agents reporting in.
#pragma once
#include <windows.h>
#include <map>
#include <string>

// Browsers and download managers give an unfinished file a temporary ending and rename it when it is complete.
class DownloadWatch {
    std::wstring dir_; std::map<std::wstring, ULONGLONG> size_;   // unfinished files and their last known size
    std::map<std::wstring, bool> active_;                        // the ones seen growing: only these count, not old leftovers
    ULONGLONG emptySince_ = 0; bool seen_ = false;

    static bool unfinished(const wchar_t* n) {
        const wchar_t* e = wcsrchr(n, L'.'); if (!e) return false;
        for (const wchar_t* x : { L".crdownload", L".part", L".partial", L".opdownload", L".download", L".fdmdownload", L".aria2", L".!qB", L".!ut" }) if (!lstrcmpiW(e, x)) return true;
        return false;
    }
    // A folder listing can show an old size for a file that is still being written, so ask the file itself.
    static bool info(const std::wstring& path, ULONGLONG& size, bool& fresh) {
        HANDLE f = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        BY_HANDLE_FILE_INFORMATION i; bool ok = GetFileInformationByHandle(f, &i) != 0; CloseHandle(f); if (!ok) return false;
        FILETIME t; GetSystemTimeAsFileTime(&t);
        ULONGLONG now = ((ULONGLONG)t.dwHighDateTime << 32) | t.dwLowDateTime, w = ((ULONGLONG)i.ftLastWriteTime.dwHighDateTime << 32) | i.ftLastWriteTime.dwLowDateTime;
        size = ((ULONGLONG)i.nFileSizeHigh << 32) | i.nFileSizeLow; fresh = now < w + 60 * 10000000ull; return true;
    }
public:
    DownloadWatch() {}
    explicit DownloadWatch(const std::wstring& dir) : dir_(dir) {}
    void sample() {
        std::map<std::wstring, ULONGLONG> cur; std::map<std::wstring, bool> act; WIN32_FIND_DATAW d;
        HANDLE h = FindFirstFileW((dir_ + L"\\*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return;   // folder unreachable: change nothing
        do {
            if (!unfinished(d.cFileName)) continue;
            ULONGLONG size = 0; bool fresh = false; std::wstring n = d.cFileName;
            auto old = size_.find(n); bool was = active_.count(n) != 0;
            if (!info(dir_ + L"\\" + n, size, fresh)) { if (was) { act[n] = true; cur[n] = old != size_.end() ? old->second : 0; } continue; }
            cur[n] = size; if (was || fresh || (old != size_.end() && size != old->second)) act[n] = true;
        } while (FindNextFileW(h, &d));
        FindClose(h); size_.swap(cur); active_.swap(act);
        if (!active_.empty()) { seen_ = true; emptySince_ = 0; } else if (seen_ && !emptySince_) emptySince_ = GetTickCount64();
    }
    int left() const { return (int)active_.size(); }
    bool seen() const { return seen_; }
    int doneSeconds() const { return emptySince_ ? (int)((GetTickCount64() - emptySince_) / 1000) : 0; }
};

// Agents run "Sahran.exe --agent-start" and "--agent-done" from their hooks. Several can work side by side.
class AgentWatch {
    std::map<LPARAM, bool> busy_; ULONGLONG idleSince_ = 0;
public:
    void event(bool start, LPARAM session) {
        if (start) busy_[session] = true; else busy_.erase(session);
        idleSince_ = busy_.empty() ? GetTickCount64() : 0;
    }
    int working() const { return (int)busy_.size(); }
    int idleSeconds() const { return idleSince_ ? (int)((GetTickCount64() - idleSince_) / 1000) : -1; }   // -1 = still working, or not heard from
    void forgetIdle() { idleSince_ = 0; }
};

// What a hook tells us on its standard input, as JSON.
struct HookInput {
    LPARAM session = 0;          // hash of session_id, to tell parallel sessions apart; 0 if there is none
    bool background = false;     // the turn ended, but tasks it started are still running
};
static HookInput readHookInput() {
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE); std::string s; HookInput r; ULONGLONG t0 = GetTickCount64();
    if (!in || in == INVALID_HANDLE_VALUE || GetFileType(in) != FILE_TYPE_PIPE) return r;
    while (GetTickCount64() - t0 < 1500 && s.size() < 8u << 20) {
        DWORD n = 0; static char buf[65536];
        if (!PeekNamedPipe(in, nullptr, 0, nullptr, &n, nullptr)) break;       // closed: that was all of it
        if (!n) { Sleep(5); continue; }
        if (!ReadFile(in, buf, min(n, (DWORD)sizeof buf), &n, nullptr) || !n) break;
        s.append(buf, n);
    }
    // Quotes inside JSON text are escaped, so these keys can't be matched inside a message.
    size_t k = s.find("\"session_id\"");
    if (k != std::string::npos) {
        size_t a = s.find('"', k + 12), b = a == std::string::npos ? a : s.find('"', a + 1);
        if (b != std::string::npos) { unsigned h = 2166136261u; for (size_t i = a + 1; i < b; i++) h = (h ^ (unsigned char)s[i]) * 16777619u; r.session = (LPARAM)(h & 0x7fffffff); }
    }
    k = s.find("\"background_tasks\"");
    if (k != std::string::npos) {
        k = s.find_first_not_of(" \t\r\n:", k + 18);
        if (k != std::string::npos && s[k] == '[') { k = s.find_first_not_of(" \t\r\n", k + 1); r.background = k != std::string::npos && s[k] != ']'; }
    }
    return r;
}
