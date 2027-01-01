/* 仅供手工试跑使用。无参数做内存自检，--sample 只创建全新的临时库。 */
#define _POSIX_C_SOURCE 200809L
#include "services/storage/storage_service.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int main(int argc, char **argv)
{
    char dir[] = "/run/aiwatch-p62-XXXXXX";
    char file[sizeof dir + sizeof "/test.db"];
    const char *path = ":memory:";
    if (argc != 1) {
        if (argc != 2 || strcmp(argv[1], "--sample")) return 2;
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
    const int64_t now = time(NULL);
    const struct storage_clock clock = {0};
    const struct storage_event sample[] = {
        { .kind = STORE_SETTINGS, .timestamp = now, .prefs = prefs },
        { .kind = STORE_GOAL, .timestamp = now, .goal = 8000 },
        { .kind = STORE_STEPS, .timestamp = now, .steps = 6420, .active_ms = 32 * 60000 }
    };
    struct storage_snapshot state;
    const bool ok = now > 0 && storage_flush(db, &clock, sample, sizeof sample / sizeof *sample,
                                            false, now, &state);
    storage_close(db);
    if (!ok || state.today != 6420 || state.week[STATS_TODAY].goal != 8000 ||
        state.week[STATS_TODAY].active_ms != 32 * 60000) {
        fputs("P6.2 sample setup failed\n", stderr);
        return 1;
    }
    puts(argc == 1 ? "[PASS] P6.2 demo storage" : path);
    return 0;
}
