#define _POSIX_C_SOURCE 200809L
#include "app/system_monitor.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "[FAIL] line %d: %s\n", __LINE__, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void test_metrics(void)
{
    struct system_sample a = {
        .total = 100, .idle = 50, .elapsed_ns = 10, .process_ns = 1
    };
    struct system_sample b = {
        .total = 500, .idle = 350, .elapsed_ns = 110, .process_ns = 151,
        .total_kib = 1000, .available_kib = 400, .resident_bytes = 10485760,
    };
    struct system_metrics m = system_metrics_between(a, b);
    CHECK(m.cpu_pct == 25 && m.app_pct == 150);
    CHECK(m.ram_pct == 60 && m.rss_mib == 10);
    m = system_metrics_between((struct system_sample){0}, b);
    CHECK(m.cpu_pct < 0 && m.app_pct < 0 && m.ram_pct == 60);
    m = system_metrics_between(b, a);
    CHECK(m.cpu_pct < 0 && m.app_pct < 0 && m.ram_pct < 0 && m.rss_mib < 0);
    b.idle = 451;
    b.available_kib = 1001;
    b.process_ns = 0;
    m = system_metrics_between(a, b);
    CHECK(m.cpu_pct < 0 && m.app_pct < 0 && m.ram_pct < 0);
    b.idle = 450;
    b.process_ns = a.process_ns;
    m = system_metrics_between(a, b);
    CHECK(m.cpu_pct == 0 && m.app_pct == 0);
}

static struct system_metrics receive(struct system_monitor *monitor, uint32_t now)
{
    struct system_metrics metrics;
    for (int i = 0; i < 1000; ++i) {
        if (system_monitor_poll(monitor, true, now, &metrics)) {
            return metrics;
        }
        nanosleep(&(struct timespec){ .tv_nsec = 2000000L }, NULL);
    }
    fprintf(stderr, "[FAIL] monitor timeout\n");
    exit(EXIT_FAILURE);
}

static void test_monitor(void)
{
    struct system_monitor m = {0};
    struct system_metrics result;
    uint32_t start = UINT32_MAX - 500U;
    CHECK(!system_monitor_poll(&m, false, start, &result) && !m.started);
    CHECK(system_monitor_poll(&m, true, start, &result));
    CHECK(m.started && m.pending && result.app_pct < 0);
    /* 首个请求未取回就离页，重入时必须丢弃旧结果。 */
    CHECK(!system_monitor_poll(&m, false, start, &result));
    CHECK(system_monitor_poll(&m, true, start, &result));
    result = receive(&m, start);
    CHECK(result.cpu_pct < 0 && result.app_pct < 0);
    CHECK(result.ram_pct >= 0 && result.ram_pct <= 100 && result.rss_mib > 0);
    CHECK(!system_monitor_poll(&m, true, start + 999U, &result) && !m.pending);
    nanosleep(&(struct timespec){ .tv_sec = 1 }, NULL);
    result = receive(&m, start + 1000U);
    CHECK(result.cpu_pct >= 0 && result.cpu_pct <= 100 && result.app_pct >= 0);
    CHECK(!system_monitor_poll(&m, false, 2000, &result));
    CHECK(!system_monitor_poll(&m, false, 60000, &result) && !m.pending);
    CHECK(system_monitor_poll(&m, true, 60001, &result));
    CHECK(result.cpu_pct < 0 && result.rss_mib < 0);
    result = receive(&m, 60001);
    CHECK(result.app_pct < 0 && result.cpu_pct < 0 && result.rss_mib > 0);
    CHECK(!system_monitor_poll(&m, true, 61001, &result) && m.pending);
    system_monitor_stop(&m);
    CHECK(!m.started);
}

int main(void)
{
    test_metrics();
    test_monitor();
    puts("[PASS] System metrics and monitor");
    return EXIT_SUCCESS;
}
