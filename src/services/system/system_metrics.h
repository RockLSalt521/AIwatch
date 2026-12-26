#ifndef AIWATCH_SYSTEM_METRICS_H
#define AIWATCH_SYSTEM_METRICS_H

#include <stdint.h>

struct system_sample {
    uint64_t total, idle;
    uint64_t elapsed_ns, process_ns;
    uint64_t total_kib, available_kib, resident_bytes;
};

struct system_metrics {
    double cpu_pct, app_pct, ram_pct, rss_mib;  /* 负数表示暂无有效数据。 */
};

struct system_sample system_metrics_read(void);
struct system_metrics system_metrics_between(struct system_sample before,
                                             struct system_sample now);

#endif
