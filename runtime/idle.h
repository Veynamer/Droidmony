// Memory policy for idle HarmonyOS services. Sizes from /proc/meminfo are in KiB.
#pragma once
namespace idle {
using Size = unsigned long;
constexpr Size budget = 4ul << 20;
constexpr int cold = 20, pageout = 21; // Linux MADV_COLD, MADV_PAGEOUT
inline bool starts(const char *s, const char *key) {
    while (*key) if (*s++ != *key++) return false;
    return true;
}
inline Size kib(const char *s, const char *key) {
    while (*s) {
        if (starts(s, key)) {
            while (*key++) ++s;
            while (*s == ' ') ++s;
            Size n = 0;
            while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0';
            return starts(s, " kB\n") ? n : 0;
        }
        while (*s && *s++ != '\n') {}
    }
    return 0;
}
inline bool eligible(const char *info) {
    Size total = kib(info, "MemTotal:"); // Same 4 GB tier as Meter.soldRamGb
    return total > (3ul << 20) && total <= (4ul << 20) && kib(info, "SwapTotal:") > 0;
}
inline bool pressure(const char *info) {
    Size available = kib(info, "MemAvailable:"), free = kib(info, "SwapFree:"), total = kib(info, "SwapTotal:");
    return available && available < 768 * 1024 && free >= 256 * 1024 && free <= total && free >= total / 5;
}
// A request to page out cannot select a swap device. Require a complete list, all zRAM.
inline bool onlyZram(const char *s) {
    if (!starts(s, "Filename")) return false;
    bool found = false;
    for (;;) {
        while (*s && *s != '\n') ++s;
        if (!*s++) return false;
        if (!*s) return found;
        if (starts(s, "/dev/block/zram")) s += 15;
        else if (starts(s, "/dev/zram")) s += 9;
        else return false;
        if (*s < '0' || *s > '9') return false;
        while (*s >= '0' && *s <= '9') ++s;
        if (*s != ' ' && *s != '\t') return false;
        while (*s == ' ' || *s == '\t') ++s;
        if (!starts(s, "partition")) return false;
        found = true;
    }
}
inline Size hex(const char *&s) {
    Size n = 0;
    while (true) {
        if (*s >= '0' && *s <= '9') n = n * 16 + *s - '0';
        else if (*s >= 'a' && *s <= 'f') n = n * 16 + *s - 'a' + 10;
        else return n;
        ++s;
    }
}
// Only private, writable heap mappings. Never guess what an unnamed mapping holds.
inline Size heap(const char *s, Size &at) {
    at = hex(s);
    if (!at || *s++ != '-') return 0;
    Size end = hex(s);
    if (end <= at || !starts(s, " rw-p ")) return 0;
    s += 6;
    if (hex(s) || !starts(s, " 00:00 0 ")) return 0;
    s += 9;
    while (*s == ' ') ++s;
    if (!starts(s, "[heap]") && !starts(s, "[anon:native_heap:") && !starts(s, "[anon:libc_malloc]")) return 0;
    return end - at;
}
}
