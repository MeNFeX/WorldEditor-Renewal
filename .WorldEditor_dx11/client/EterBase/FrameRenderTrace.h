#pragma once
// Diagnostic ONLY: records CPU submission/timeline, not GPU execution time.
// Writes <client root>\logs\alltimerendered.txt. Main thread only.
// Create logs\alltimerendered.disable before launch to disable, or toggle while running
// (checked every 120 frames). File rotates at 64 MiB; no unbounded file growth.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "ClientPath.h"
namespace FrameRenderTrace {
struct Event { char name[72]; double value; char kind; };
struct State {
    LARGE_INTEGER freq, start;
    unsigned long long id;
    Event events[96];
    unsigned count, dropped, sinceFlush;
    bool active, enabled;
    FILE* fp;
    char path[MAX_PATH], older[MAX_PATH];
    State() : id(0), count(0), dropped(0), sinceFlush(0), active(false), enabled(true), fp(NULL) {
        freq.QuadPart = 0; start.QuadPart = 0; path[0] = 0; older[0] = 0;
    }
    ~State() { if (fp) fclose(fp); }
};
inline State& Get() { static State s; return s; }
inline void CopyLabel(char* dst, size_t cap, const char* src) {
    if (!src) src = "unknown";
    size_t i = 0;
    while (src[i] && i + 1 < cap) {
        const unsigned char c = (unsigned char)src[i];
        dst[i] = (c >= 32 && c <= 126 && c != '|' && c != '=' && c != '\\') ? c : '_';
        ++i;
    }
    dst[i] = 0;
}
inline void SetPaths(State& s) {
    if (s.path[0]) return;
    const char* root = ClientPath_GetClientRoot();
    if (!root || !root[0]) root = ".";
    char dir[MAX_PATH];
    _snprintf_s(dir, sizeof(dir), _TRUNCATE, "%s\\%s", root, CLIENT_LOGS_DIR);
    CreateDirectoryA(dir, NULL);
    _snprintf_s(s.path, sizeof(s.path), _TRUNCATE, "%s\\alltimerendered.txt", dir);
    _snprintf_s(s.older, sizeof(s.older), _TRUNCATE, "%s\\alltimerendered.previous.txt", dir);
}
inline void RefreshEnabled(State& s) {
    if (s.id % 120 != 1) return;
    SetPaths(s);
    char marker[MAX_PATH];
    const char* root = ClientPath_GetClientRoot();
    _snprintf_s(marker, sizeof(marker), _TRUNCATE, "%s\\%s\\alltimerendered.disable", (root && root[0]) ? root : ".", CLIENT_LOGS_DIR);
    s.enabled = (GetFileAttributesA(marker) == INVALID_FILE_ATTRIBUTES);
}
inline void Begin() {
    State& s = Get();
    ++s.id;
    RefreshEnabled(s);
    s.count = 0; s.dropped = 0; s.active = s.enabled;
    if (!s.active) return;
    if (!s.freq.QuadPart) QueryPerformanceFrequency(&s.freq);
    QueryPerformanceCounter(&s.start);
}
inline bool Enabled() { return Get().active; }
inline void Record(const char* name, char kind, double val) {
    State& s = Get();
    if (!s.active) return;
    if (s.count >= sizeof(s.events)/sizeof(s.events[0])) { ++s.dropped; return; }
    Event& e = s.events[s.count++];
    CopyLabel(e.name, sizeof(e.name), name);
    e.value = val; e.kind = kind;
}
inline double ElapsedMs() {
    State& s = Get();
    if (!s.active || !s.freq.QuadPart) return 0.0;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    return (double)(now.QuadPart - s.start.QuadPart) * 1000.0 / (double)s.freq.QuadPart;
}
inline void Mark(const char* name) { if (Enabled()) Record(name, 't', ElapsedMs()); }
inline void Value(const char* name, double number) { if (Enabled()) Record(name, 'v', number); }
inline void Duration(const char* name, double ms) { if (Enabled() && ms >= 0.0) Record(name, 'd', ms); }
inline void End() {
    State& s = Get();
    if (!s.active) return;
    const double total = ElapsedMs();
    s.active = false;
    SetPaths(s);
    if (!s.fp) {
        // Retain the latest 64 MiB of logs across two files, and avoid truncating older sessions.
        WIN32_FILE_ATTRIBUTE_DATA a;
        if (GetFileAttributesExA(s.path, GetFileExInfoStandard, &a) && a.nFileSizeHigh == 0 && a.nFileSizeLow >= 64u*1024u*1024u) {
            DeleteFileA(s.older); MoveFileExA(s.path, s.older, MOVEFILE_REPLACE_EXISTING);
        }
        s.fp = fopen(s.path, "ab");
        if (!s.fp) { OutputDebugStringA("FrameRenderTrace: FAILED to open logs/alltimerendered.txt\n"); return; }
        OutputDebugStringA("FrameRenderTrace: logging to logs/alltimerendered.txt\n");
        setvbuf(s.fp, NULL, _IOFBF, 256*1024);
    }
    // Prepare a single buffered write: avoid dozens of stdio calls at 500+ FPS.
    char line[12288];
    SYSTEMTIME t; GetLocalTime(&t);
    int n = _snprintf_s(line, sizeof(line), _TRUNCATE,
        "%04u-%02u-%02uT%02u:%02u:%02u.%03u frame=%llu total_cpu_ms=%.3f",
        t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, s.id, total);
    if (n < 0) n = 0;
    size_t used = (size_t)n;
    for (unsigned i = 0; i < s.count && used < sizeof(line) - 128; ++i) {
        n = _snprintf_s(line + used, sizeof(line) - used, _TRUNCATE,
            " | %c:%s=%.3f", s.events[i].kind, s.events[i].name, s.events[i].value);
        if (n < 0) break;
        used += (size_t)n;
    }
    if (s.dropped && used < sizeof(line) - 40) {
        n = _snprintf_s(line + used, sizeof(line) - used, _TRUNCATE, " | dropped=%u", s.dropped);
        if (n > 0) used += (size_t)n;
    }
    if (used < sizeof(line) - 2) { line[used++] = '\n'; }
    fwrite(line, 1, used, s.fp);
    // Flush at most once every 60 frames, or immediately for slow frames.
    if (++s.sinceFlush >= 60 || total >= 100.0) { fflush(s.fp); s.sinceFlush = 0; }
    // Rotation is checked only once per 600 frames (not every frame).
    if ((s.id % 600) == 0) {
        const long pos = ftell(s.fp);
        if (pos >= 64L*1024L*1024L) {
            fclose(s.fp); s.fp = NULL;
            DeleteFileA(s.older);
            MoveFileExA(s.path, s.older, MOVEFILE_REPLACE_EXISTING);
        }
    }
}
struct FrameScope {
    FrameScope() { Begin(); Mark("process.begin"); }
    ~FrameScope() { Mark("process.end"); End(); }
};
}
