/* 仅供手工试跑使用。无参数做内存自检，--sample 和 --stats 只创建全新的临时库。 */
#define _POSIX_C_SOURCE 200809L
#include "services/storage/storage_service.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* 前六个本地日历日各有一条活动记录，最近五天各有一次虚构测量。 */
static bool add_stats(struct sqlite3 *db, const struct storage_clock *clock,
                      time_t now, struct storage_snapshot *state)
{
    static const unsigned steps[STATS_TODAY] = {5280, 7140, 0, 9200, 5760, 7380};
    static const unsigned minutes[STATS_TODAY] = {25, 36, 0, 47, 28, 38};
    struct storage_event events[2 * STATS_TODAY];
    size_t count = 0;
    struct tm today;
    if (!localtime_r(&now, &today)) return false;
    for (int i = 0; i < STATS_TODAY; ++i) {
        /* 从当地正午向前数日期，跨月或切换夏令时也不按固定秒数倒推。 */
        struct tm day = today;
        day.tm_mday -= STATS_TODAY - i;
        day.tm_hour = 12;
        day.tm_min = day.tm_sec = 0;
        day.tm_isdst = -1;
        const time_t at = mktime(&day);
        if (at <= 0) return false;
        events[count++] = (struct storage_event){
            .kind = STORE_STEPS, .timestamp = at, .steps = steps[i],
            .active_ms = minutes[i] * 60000u
        };
        if (i > 0) {
            events[count++] = (struct storage_event){
                .kind = STORE_HEALTH, .timestamp = at,
                .health = { .contact = i, .bpm = 71 + i, .spo2 = 97 + i % 2 }
            };
        }
    }
    if (!storage_flush(db, clock, events, count, false, now, state)) return false;
    for (int i = 0; i < STATS_TODAY; ++i) {
        const struct stats_day *day = &state->week[i];
        if (day->steps != steps[i] || day->active_ms != minutes[i] * 60000u ||
            day->goal != 8000) return false;
    }
    struct health_page page;
    return state->records == 5 &&
           storage_history(db, 0, &page) && page.count == 4 && page.more &&
           storage_history(db, 1, &page) && page.count == 1 && !page.more;
}

int main(int argc, char **argv)
{
    char dir[] = "/run/aiwatch-p62-XXXXXX";
    char file[sizeof dir + sizeof "/test.db"];
    const char *path = ":memory:";
    const bool stats = argc == 2 && strcmp(argv[1], "--stats") == 0;
    if (argc != 1) {
        if (argc != 2 || (!stats && strcmp(argv[1], "--sample"))) return 2;
        if (!mkdtemp(dir)) {
            perror("mkdtemp");
            return 1;
        }
        snprintf(file, sizeof file, "%s/test.db", dir);
        path = file;
    }

    /* 用正式存储接口写入示例，便于空白设备观察进度点。 */
    struct watch_preferences prefs;
    struct sqlite3 *db = storage_open(path, &prefs);
    if (!db) return 1;
    prefs.timeout_seconds = 15;
    prefs.wrist = (struct motion_wrist_config){ true, MOTION_AXIS_NEG_Z };
    const time_t now = time(NULL);
    const struct storage_clock clock = {0};
    const struct storage_event sample[] = {
        { .kind = STORE_SETTINGS, .timestamp = now, .prefs = prefs },
        { .kind = STORE_GOAL, .timestamp = now, .goal = 8000 },
        { .kind = STORE_STEPS, .timestamp = now, .steps = 6420, .active_ms = 32 * 60000 }
    };
    struct storage_snapshot state;
    bool ok = now > 0 && storage_flush(db, &clock, sample, sizeof sample / sizeof *sample,
                                      false, now, &state);
    if (ok && stats) ok = add_stats(db, &clock, now, &state);
    storage_close(db);
    if (!ok || state.today != 6420 || state.week[STATS_TODAY].goal != 8000 ||
        state.week[STATS_TODAY].active_ms != 32 * 60000) {
        fputs(stats ? "P6.4.3 stats setup failed\n" : "P6.2 sample setup failed\n", stderr);
        return 1;
    }
    puts(argc == 1 ? "[PASS] P6.2 demo storage" : path);
    return 0;
}
