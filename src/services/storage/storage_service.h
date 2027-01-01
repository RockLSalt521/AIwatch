#ifndef AIWATCH_STORAGE_SERVICE_H
#define AIWATCH_STORAGE_SERVICE_H

#include "services/motion/motion_service.h"
#include "services/statistics/statistics_service.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct sqlite3;

struct watch_preferences {
    unsigned timeout_seconds;
    int volume_percent;  /* -1 表示还没有读到过 USB 声卡。 */
    struct motion_wrist_config wrist;
    unsigned menu_layout;  /* 0 星轨，1 蜂窝，2 列表。已保存的编号保持不变。 */
};

enum storage_kind { STORE_SETTINGS, STORE_STEPS, STORE_HEALTH, STORE_GOAL };

struct storage_event {
    enum storage_kind kind;
    int64_t timestamp;  /* 未校时时为 0，保留本次开机内的采样秒数。 */
    int64_t uptime;
    uint32_t active_ms;
    union {
        unsigned goal;
        struct watch_preferences prefs;
        uint32_t steps;
        struct {
            uint64_t contact;
            unsigned bpm;
            unsigned spo2;
        } health;
    };
};

struct storage_snapshot {
    int64_t today;
    int64_t records;
    struct stats_day week[STATS_DAYS];
    bool notify_goal;
};

struct storage_clock {
    char boot_id[37];
    char session[33];
    int64_t boot_epoch;
};

struct sqlite3 *storage_open(const char *path, struct watch_preferences *prefs);
void storage_close(struct sqlite3 *db);
bool storage_history(struct sqlite3 *db, int64_t page, struct health_page *result);

/* 单个事务内完成写入和快照读取。失败后整个批次可重新提交。 */
bool storage_flush(struct sqlite3 *db, const struct storage_clock *clock,
                   const struct storage_event *events, size_t count,
                   bool reconcile, int64_t now, struct storage_snapshot *result);

#endif
