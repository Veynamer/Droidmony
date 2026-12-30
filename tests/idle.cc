// Run on the build host with c++ -std=c++20 tests/idle.cc -o build/test-idle && build/test-idle
#include "../runtime/idle.h"
#include <cassert>

int main() {
    using namespace idle;
    assert(eligible("MemTotal:  3705396 kB\nSwapTotal: 2097152 kB\n"));
    assert(eligible("MemTotal: 4194304 kB\nSwapTotal: 2097152 kB\n"));
    assert(!eligible("MemTotal: 3145728 kB\nSwapTotal: 2097152 kB\n"));
    assert(!eligible("MemTotal: 5600000 kB\nSwapTotal: 2097152 kB\n"));
    assert(!eligible("MemTotal: 3705396 kB\nSwapTotal: 0 kB\n"));
    assert(!eligible("SwapTotal: 2097152 kB\n"));
    assert(pressure("MemAvailable: 520000 kB\nSwapTotal: 2097152 kB\nSwapFree: 1000000 kB\n"));
    assert(!pressure("MemAvailable: 786432 kB\nSwapTotal: 2097152 kB\nSwapFree: 1000000 kB\n"));
    assert(!pressure("MemAvailable: 520000 kB\nSwapTotal: 2097152 kB\nSwapFree: 300000 kB\n"));
    assert(!pressure("MemAvailable: 520000 kB\nSwapTotal: 512000 kB\nSwapFree: 200000 kB\n"));
    assert(!pressure("SwapTotal: 2097152 kB\nSwapFree: 1000000 kB\n"));
    assert(onlyZram("Filename Type Size Used Priority\n/dev/block/zram0    partition 1024 0 1\n/dev/zram1\tpartition 2048 0 2\n"));
    assert(!onlyZram("Filename Type\n/dev/block/zram0 partition 1024 0 1\n/swapfile file 1024 0 0\n"));
    assert(!onlyZram("Filename Type\n/dev/zram0 partition 1"));
    assert(!onlyZram("Filename Type\n"));
    assert(!onlyZram(""));
    Size at;
    assert(heap("7a0000-7c0000 rw-p 00000000 00:00 0  [anon:native_heap:brk]", at) == 0x20000 && at == 0x7a0000);
    assert(heap("1000-2000 rw-p 00000000 00:00 0  [heap]", at) == 4096);
    assert(!heap("1000-2000 rw-s 00000000 00:00 0  [heap]", at));
    assert(!heap("1000-2000 rw-p 00000000 00:00 0  [anon:stack:17]", at));
    assert(!heap("1000-2000 rw-p 00000000 00:00 0", at));
    assert(!heap("1000-2000 rw-p 00000000 00:01 1  /dev/mali0", at));
    assert(!heap("1000-2000 r-xp 00000000 00:00 0  [anon:libc_malloc]", at));
}
