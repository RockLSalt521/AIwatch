#define _POSIX_C_SOURCE 200809L
#include "system_metrics.h"

#include <inttypes.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static uint64_t clock_ns(clockid_t id)
{
    struct timespec ts;
    if (clock_gettime(id, &ts) != 0) {
        return 0;
    }
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

struct system_sample system_metrics_read(void)
{
    struct system_sample s = {0};
    s.elapsed_ns = clock_ns(CLOCK_MONOTONIC);
    s.process_ns = clock_ns(CLOCK_PROCESS_CPUTIME_ID);

    /* 与基线一致，只累加前八项，排除已经计入 user/nice 的 guest。 */
    FILE *f = fopen("/proc/stat", "r");
    if (f != NULL) {
        char line[512];
        uint64_t a[8];
        if (fgets(line, sizeof line, f) &&
            sscanf(line, "cpu %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64
                         " %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64,
                   &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7]) == 8) {
            for (int i = 0; i < 8; ++i) {
                s.total += a[i];
            }
            s.idle = a[3] + a[4];
        }
        fclose(f);
    }

    f = fopen("/proc/meminfo", "r");
    if (f != NULL) {
        char line[160];
        int have_total = 0, have_available = 0;
        while (fgets(line, sizeof line, f)) {
            if (sscanf(line, "MemTotal: %" SCNu64, &s.total_kib) == 1) {
                have_total = 1;
            } else if (sscanf(line, "MemAvailable: %" SCNu64, &s.available_kib) == 1) {
                have_available = 1;
            }
            if (have_total && have_available) {
                break;
            }
        }
        if (!have_available) {
            s.total_kib = 0;
        }
        fclose(f);
    }

    f = fopen("/proc/self/statm", "r");
    if (f != NULL) {
        uint64_t pages;
        long size = sysconf(_SC_PAGESIZE);
        if (size > 0 && fscanf(f, "%*s %" SCNu64, &pages) == 1) {
            s.resident_bytes = pages * (uint64_t)size;
        }
        fclose(f);
    }
    return s;
}

struct system_metrics system_metrics_between(struct system_sample before,
                                             struct system_sample now)
{
    struct system_metrics m = { -1, -1, -1, -1 };
    if (now.total_kib && now.available_kib <= now.total_kib) {
        m.ram_pct = 100.0 * (now.total_kib - now.available_kib) / now.total_kib;
    }
    if (now.resident_bytes) {
        m.rss_mib = now.resident_bytes / 1048576.0;
    }

    /* 首帧和唤醒后只展示内存，不把上次离页时的计数混入本次。 */
    if (!before.elapsed_ns || now.elapsed_ns <= before.elapsed_ns) {
        return m;
    }
    if (before.total && now.total > before.total && now.idle >= before.idle) {
        uint64_t total = now.total - before.total;
        uint64_t idle = now.idle - before.idle;
        if (total >= idle) {
            m.cpu_pct = 100.0 * (total - idle) / total;
        }
    }
    /* 整机按所有核心归一化，应用按单核计，多线程时允许超过 100%。 */
    if (before.process_ns && now.process_ns >= before.process_ns) {
        m.app_pct = 100.0 * (now.process_ns - before.process_ns) /
                    (now.elapsed_ns - before.elapsed_ns);
    }
    return m;
}
