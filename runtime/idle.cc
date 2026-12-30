#include "arena.h"
#include "idle.h"

static bool read_proc(const char *path, char (&buf)[1024], bool complete = false) {
    i64 fd = sc(N_openat, -100, (u64)path, 02000000);
    if (fd < 0) return false;
    i64 n = sc(N_read, fd, (u64)buf, sizeof buf - 1);
    char extra;
    if (complete && n > 0 && sc(N_read, fd, (u64)&extra, 1) != 0) n = -1;
    sc(N_close, fd);
    if (n <= 0) return false;
    buf[n] = 0;
    return true;
}

static bool zram_only(char (&buf)[1024]) {
    return read_proc("/proc/swaps", buf, true) && idle::onlyZram(buf);
}

void idle_setup() {
    char buf[1024];
    if (!read_proc("/proc/meminfo", buf) || !idle::eligible(buf)) return;
    bool zram = zram_only(buf);
    A->idle_advice = zram ? idle::pageout : idle::cold;
    say("msh: 4 GB idle services: %s\n", zram ? "MADV_PAGEOUT (zram)" : "MADV_COLD");
}

static u64 cpu_time() {
    u64 t[2];
    return sc(N_clock, 2, (u64)t) ? ~0ul : t[0] * 1000000000 + t[1]; // CLOCK_PROCESS_CPUTIME_ID
}

static void trim(u32 *event, u32 seen) {
    char buf[1024], line[192];
    if (!read_proc("/proc/meminfo", buf) || !idle::eligible(buf) || !idle::pressure(buf)) return;
    int advice = A->idle_advice == idle::pageout && zram_only(buf) ? idle::pageout : idle::cold;
    i64 fd = sc(N_openat, -100, (u64)"/proc/self/maps", 02000000);
    if (fd < 0) return;
    u64 left = idle::budget, used = 0;
    bool stop = false;
    for (int reads = 0; reads < 256 && !stop && left && __atomic_load_n(event, __ATOMIC_ACQUIRE) == seen; ++reads) {
        i64 n = sc(N_read, fd, (u64)buf, sizeof buf);
        if (n <= 0) break;
        for (i64 i = 0; i < n; ++i) {
            if (buf[i] != '\n') { if (used < sizeof line) line[used++] = buf[i]; continue; }
            if (used == sizeof line) { used = 0; continue; }
            line[used] = 0;
            used = 0;
            u64 at, size = idle::heap(line, at);
            if (size > left) size = left;
            while (size) {
                u64 chunk = size < 262144 ? size : 262144;
                if (__atomic_load_n(event, __ATOMIC_ACQUIRE) != seen || advise(at, chunk, advice)) { stop = true; break; }
                size -= chunk;
                at += chunk;
                left -= chunk;
            }
            if (stop || !left) break;
        }
    }
    sc(N_close, fd);
    if (left < idle::budget && !__atomic_exchange_n(&A->idle_reported, 1, __ATOMIC_RELAXED))
        say("msh: first idle heap advice %d accepted for %d KiB\n", (u64)advice, (idle::budget - left) >> 10);
}

// One Binder worker per sa_main, outside the Binder lock. Only the first long idle
// wait gets a timeout. A wakeup before then still has the normal futex semantics.
bool idle_service;
i64 idle_wait(u32 *event, u32 seen) {
    static u32 state;
    if (__atomic_load_n(&state, __ATOMIC_RELAXED)) return fwait(event, seen);
    u32 ready = 0;
    if (!__atomic_compare_exchange_n(&state, &ready, 1, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return fwait(event, seen);
    static u32 attempts;
    u64 before = cpu_time();
    i64 r = fwait(event, seen, (8ul + mypid() % 8) * 1000000000);
    if (r != -110) {
        // Stop polling the CPU clock for a busy service.
        if (++attempts < 128) __atomic_store_n(&state, 0, __ATOMIC_RELEASE);
        return r;
    }
    u64 after = cpu_time();
    if (after >= before && after != ~0ul && after - before < 50000000) trim(event, seen);
    return r; // do_read checks the queues again after a timeout
}
