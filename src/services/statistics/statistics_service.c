#include "statistics_service.h"

bool statistics_valid_goal(unsigned goal)
{
    return goal && goal <= GOAL_LIMIT && goal % GOAL_INTERVAL == 0;
}

struct stats_summary statistics_summarize(const struct stats_day week[STATS_DAYS])
{
    struct stats_summary sum = {0};
    for (unsigned i = 0; i < STATS_DAYS; ++i) {
        const int64_t steps = week[i].steps;
        if (steps < 0) {
            continue;
        }
        ++sum.days;
        sum.total += steps;
        if (steps > sum.peak) {
            sum.peak = steps;
        }
    }
    /* 只对有记录的日期求均值，零步日参加，缺失日不参加。 */
    if (sum.days) {
        sum.average = (sum.total + sum.days / 2) / sum.days;
    }
    return sum;
}
