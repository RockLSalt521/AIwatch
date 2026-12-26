#ifndef AIWATCH_STATISTICS_SERVICE_H
#define AIWATCH_STATISTICS_SERVICE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STATS_DAYS = 7, STATS_TODAY = STATS_DAYS - 1, HISTORY_PAGE_SIZE = 4,
    GOAL_INTERVAL = 500, GOAL_LIMIT = 30000, GOAL_DEFAULT = 8000
};

struct stats_day {
    char date[11];
    unsigned weekday;
    unsigned goal;  /* P3 旧记录无目标，用 0 表示 */
    int64_t steps;  /* -1 表示没有记录，0 表示当天已开始记录 */
    int64_t active_ms;
};

struct stats_summary {
    int64_t total;
    int64_t average;
    int64_t peak;
    unsigned days;
};

struct health_entry {
    int64_t measured_at;
    unsigned bpm;
    unsigned spo2;
};

struct health_page {
    struct health_entry rows[HISTORY_PAGE_SIZE];
    int64_t index;
    unsigned count;
    bool more;
    bool unavailable;
};

bool statistics_valid_goal(unsigned goal);
struct stats_summary statistics_summarize(const struct stats_day week[STATS_DAYS]);

#endif
