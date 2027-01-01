#define _POSIX_C_SOURCE 200809L
#include "app/data_manager.h"
#include "services/storage/storage_service.h"

#include <glob.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "[FAIL] %s:%d %s\n", __FILE__, __LINE__, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static int64_t scalar(sqlite3 *db, const char *sql)
{
    sqlite3_stmt *stmt = NULL;
    CHECK(sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK);
    CHECK(sqlite3_step(stmt) == SQLITE_ROW);
    CHECK(sqlite3_column_type(stmt, 0) == SQLITE_INTEGER);
    int64_t result = sqlite3_column_int64(stmt, 0);
    CHECK(sqlite3_finalize(stmt) == SQLITE_OK);
    return result;
}

static void check_dates_and_health(const char *path)
{
    struct watch_preferences prefs = {0};
    sqlite3 *db = storage_open(path, &prefs);
    CHECK(db && prefs.timeout_seconds == 30 && prefs.volume_percent == -1);
    CHECK(prefs.wrist.enabled && prefs.wrist.watch_normal == MOTION_AXIS_POS_Z);
    CHECK(prefs.menu_layout == 0);
    CHECK(scalar(db, "SELECT length(device_id) FROM settings") == 32);

    /* 在固定时区模拟本地午夜，无需修改系统时间。 */
    struct tm date = { .tm_year = 125, .tm_mon = 0, .tm_mday = 2, .tm_isdst = -1 };
    const time_t midnight = mktime(&date);
    CHECK(midnight > 0);
    struct storage_clock clock = { .boot_id = "boot-a", .session = "process-a" };
    struct storage_snapshot snapshot;
    const struct storage_event events[] = {
        { .kind = STORE_STEPS, .timestamp = midnight - 1, .steps = 12 },
        { .kind = STORE_STEPS, .timestamp = midnight, .steps = 3 },
        { .kind = STORE_HEALTH, .timestamp = midnight + 2, .health = { 1, 72, 0 } },
    };
    CHECK(storage_flush(db, &clock, events, 3, false, midnight, &snapshot));
    CHECK(snapshot.today == 3 && snapshot.records == 1);
    CHECK(scalar(db, "SELECT spo2 IS NULL FROM health_records") == 1);

    const struct storage_event refresh[] = {
        { .kind = STORE_HEALTH, .timestamp = midnight + 4, .health = { 1, 0, 97 } },
        { .kind = STORE_HEALTH, .timestamp = midnight + 9, .health = { 1, 75, 0 } },
    };
    CHECK(storage_flush(db, &clock, refresh, 2, false, midnight - 1, &snapshot));
    CHECK(snapshot.today == 12 && snapshot.records == 1);
    CHECK(scalar(db, "SELECT bpm=75 AND spo2=97 FROM health_records") == 1);
    CHECK(scalar(db, "SELECT measured_at FROM health_records") == midnight + 2);
    CHECK(scalar(db, "SELECT updated_at FROM health_records") == midnight + 9);

    /* 未校时的同一开机周期横跨午夜，重新打开后再校时。 */
    const struct storage_event early[] = {
        { .kind = STORE_STEPS, .uptime = 5, .steps = 2, .active_ms = 850 },
        { .kind = STORE_STEPS, .uptime = 14, .steps = 6, .active_ms = 3120 },
        { .kind = STORE_HEALTH, .uptime = 15, .health = { 2, 80, 0 } },
    };
    CHECK(storage_flush(db, &clock, early, 3, false, 0, &snapshot));
    CHECK(snapshot.today == -1 && snapshot.records == 2);
    storage_close(db);
    db = storage_open(path, &prefs);
    CHECK(db);
    clock.boot_epoch = midnight - 10;
    strcpy(clock.boot_id, "boot-b");
    CHECK(storage_flush(db, &clock, NULL, 0, true, midnight, &snapshot));
    CHECK(snapshot.today == 3 && scalar(db, "SELECT count(*) FROM pending_steps") == 2);
    strcpy(clock.boot_id, "boot-a");
    CHECK(storage_flush(db, &clock, NULL, 0, true, midnight, &snapshot));
    CHECK(snapshot.today == 9 && scalar(db, "SELECT count(*) FROM pending_steps") == 0);
    CHECK(snapshot.week[STATS_TODAY].active_ms == 3120);
    CHECK(snapshot.week[STATS_TODAY - 1].active_ms == 850);
    CHECK(scalar(db, "SELECT count(*) FROM stats_pending") == 0);
    CHECK(scalar(db, "SELECT measured_at FROM health_records WHERE bpm=80") == midnight + 5);
    CHECK(storage_flush(db, &clock, NULL, 0, true, midnight - 1, &snapshot));
    CHECK(snapshot.today == 14 && scalar(db, "SELECT sum(steps) FROM daily_activity") == 23);

    /* 另一个连接暂时占用写锁。失败批次重试后只累计一次。 */
    sqlite3 *other = NULL;
    CHECK(sqlite3_open(path, &other) == SQLITE_OK);
    CHECK(sqlite3_exec(other, "BEGIN IMMEDIATE", NULL, NULL, NULL) == SQLITE_OK);
    CHECK(!storage_flush(db, &clock, events, 1, false, midnight, &snapshot));
    CHECK(sqlite3_exec(other, "ROLLBACK", NULL, NULL, NULL) == SQLITE_OK);
    CHECK(sqlite3_close(other) == SQLITE_OK);
    CHECK(storage_flush(db, &clock, events, 1, false, midnight - 1, &snapshot));
    CHECK(snapshot.today == 26);
    storage_close(db);
}

static void check_restart(const char *path)
{
    CHECK(setenv("AIWATCH_DB_PATH", path, 1) == 0);
    CHECK(setenv("AIWATCH_TRUST_CLOCK", "1", 1) == 0);
    struct watch_preferences prefs;
    struct data_manager *data = data_manager_start(&prefs);
    CHECK(data && data_manager_read(data).records == 2);
    prefs.timeout_seconds = 60;
    prefs.wrist.enabled = false;
    prefs.wrist.watch_normal = MOTION_AXIS_NEG_X;
    prefs.volume_percent = 0;
    prefs.menu_layout = 1;
    data_manager_settings(data, prefs);
    CHECK(!data_manager_goal(data, 501));
    CHECK(data_manager_goal(data, 5500));
    data_manager_steps(data, 3, 1090);
    data_manager_steps(data, 4, 2040);
    CHECK(data_manager_read(data).week[STATS_TODAY].goal == 5500);
    data_manager_health(data, 1, 0, 0);
    data_manager_health(data, 1, 76, 0);
    data_manager_health(data, 1, 0, 98);
    data_manager_health(data, 2, 0, 0);
    data_manager_stop(data);

    data = data_manager_start(&prefs);
    CHECK(data && prefs.timeout_seconds == 60 && prefs.volume_percent == 0);
    CHECK(!prefs.wrist.enabled && prefs.wrist.watch_normal == MOTION_AXIS_NEG_X);
    CHECK(prefs.menu_layout == 1);
    prefs.menu_layout = 0;
    data_manager_settings(data, prefs);
    prefs.menu_layout = 2;
    data_manager_settings(data, prefs);
    CHECK(data_manager_read(data).records == 3);
    data_manager_health(data, 1, 68, 0);
    CHECK(data_manager_read(data).week[STATS_TODAY].goal == 5500);
    data_manager_steps(data, 2, 930);
    data_manager_stop(data);

    sqlite3 *db = storage_open(path, &prefs);
    CHECK(db && scalar(db, "SELECT count(*) FROM health_records") == 4);
    CHECK(prefs.menu_layout == 2);
    CHECK(scalar(db, "SELECT spo2 FROM health_records WHERE bpm=76") == 98);
    CHECK(scalar(db, "SELECT sum(steps) FROM daily_activity") == 44);
    CHECK(scalar(db, "SELECT sum(active_ms) FROM stats_day") == 850 + 3120 + 1090 + 2040 + 930);
    storage_close(db);
}

static void check_menu_layout(const char *path)
{
    struct watch_preferences prefs;
    sqlite3 *db = storage_open(path, &prefs);
    CHECK(db && prefs.menu_layout == 2);
    CHECK(scalar(db, "PRAGMA user_version") == 1);
    CHECK(scalar(db, "SELECT count(*) FROM pragma_table_info('settings')") == 7);
    /* 回退到不认识布局的旧程序后，新版仍能恢复布局和旧程序改过的设置。 */
    CHECK(sqlite3_exec(db, "UPDATE settings SET timeout_seconds=15 WHERE id=1",
                       NULL, NULL, NULL) == SQLITE_OK);
    storage_close(db);
    db = storage_open(path, &prefs);
    CHECK(db && prefs.menu_layout == 2 && prefs.timeout_seconds == 15);
    CHECK(prefs.volume_percent == 0 && !prefs.wrist.enabled);

    const struct storage_clock clock = {0};
    struct storage_snapshot snap = { .today = 99 };
    struct storage_event change = { .kind = STORE_SETTINGS, .prefs = prefs };
    change.prefs.menu_layout = 0;
    change.prefs.timeout_seconds = 60;
    /* 仅在测试连接上模拟布局写入失败，检查两张表和快照均未部分更新。 */
    CHECK(sqlite3_exec(db, "CREATE TEMP TRIGGER reject_layout BEFORE UPDATE ON menu_settings"
                       " BEGIN SELECT RAISE(ABORT,'expected test: menu layout rollback'); END;",
                       NULL, NULL, NULL) == SQLITE_OK);
    CHECK(!storage_flush(db, &clock, &change, 1, false, 0, &snap));
    CHECK(sqlite3_exec(db, "DROP TRIGGER reject_layout", NULL, NULL, NULL) == SQLITE_OK);
    CHECK(snap.today == 99 && scalar(db, "SELECT timeout_seconds FROM settings") == 15);
    CHECK(scalar(db, "SELECT menu_layout FROM menu_settings") == 2);
    change.prefs.menu_layout = 99;
    CHECK(storage_flush(db, &clock, &change, 1, false, 0, &snap));
    CHECK(scalar(db, "SELECT timeout_seconds FROM settings") == 60);
    CHECK(scalar(db, "SELECT menu_layout FROM menu_settings") == 2);
    change.prefs.menu_layout = 0;
    CHECK(storage_flush(db, &clock, &change, 1, false, 0, &snap));
    CHECK(scalar(db, "SELECT menu_layout FROM menu_settings") == 0);
    /* 模拟未知布局值和没有布局表的 P6.2 数据库。 */
    CHECK(sqlite3_exec(db, "PRAGMA ignore_check_constraints=ON;"
                       "UPDATE menu_settings SET menu_layout=4294967297;",
                       NULL, NULL, NULL) == SQLITE_OK);
    storage_close(db);
    db = storage_open(path, &prefs);
    CHECK(db && prefs.menu_layout == 0 && prefs.timeout_seconds == 60);
    CHECK(sqlite3_exec(db, "DROP TABLE menu_settings", NULL, NULL, NULL) == SQLITE_OK);
    storage_close(db);
    prefs.menu_layout = 2;
    db = storage_open(path, &prefs);
    CHECK(db && prefs.menu_layout == 0 && prefs.wrist.watch_normal == MOTION_AXIS_NEG_X);
    CHECK(scalar(db, "SELECT goal FROM stats_settings") == 5500);
    CHECK(scalar(db, "SELECT count(*) FROM health_records") == 4);
    CHECK(scalar(db, "SELECT sum(steps) FROM daily_activity") == 44);
    storage_close(db);
}

static void check_statistics(void)
{
    struct watch_preferences prefs;
    sqlite3 *db = storage_open(":memory:", &prefs);
    CHECK(db && statistics_valid_goal(500) && statistics_valid_goal(30000));
    CHECK(!statistics_valid_goal(0) && !statistics_valid_goal(30500));
    struct tm date = { .tm_year = 126, .tm_mon = 0, .tm_mday = 1, .tm_isdst = -1 };
    const time_t now = mktime(&date);
    struct storage_clock clock = { .boot_id = "stats", .session = "stats" };
    struct storage_snapshot saved;
    CHECK(storage_flush(db, &clock, NULL, 0, false, now - 1, &saved));
    CHECK(saved.today == 0 && saved.week[STATS_TODAY].goal == GOAL_DEFAULT);
    const struct storage_event batch[] = {
        { .kind = STORE_GOAL, .timestamp = now, .goal = 500 },
        { .kind = STORE_STEPS, .timestamp = now, .steps = 501, .active_ms = 254000 },
    };
    CHECK(storage_flush(db, &clock, batch, 2, false, now, &saved));
    CHECK(saved.notify_goal && saved.today == 501);
    CHECK(strcmp(saved.week[0].date, "2025-12-26") == 0 && saved.week[0].steps == -1);
    CHECK(saved.week[5].goal == GOAL_DEFAULT && saved.week[5].steps == 0);
    CHECK(saved.week[6].goal == 500 && saved.week[6].active_ms == 254000);
    struct stats_summary sum = statistics_summarize(saved.week);
    CHECK(sum.days == 2 && sum.total == 501 && sum.average == 251 && sum.peak == 501);
    CHECK(storage_flush(db, &clock, batch, 1, false, now + 10, &saved));
    CHECK(!saved.notify_goal);
    CHECK(storage_flush(db, &clock, NULL, 0, false, now + 86400, &saved));
    CHECK(saved.today == 0 && saved.week[6].goal == 500 && !saved.notify_goal);

    struct storage_event samples[5];
    for (unsigned i = 0; i < 5; ++i) {
        samples[i] = (struct storage_event){
            .kind = STORE_HEALTH, .timestamp = now, .health = { i + 1, 70 + i, 0 },
        };
    }
    CHECK(storage_flush(db, &clock, samples, 5, false, now, &saved));
    struct health_page page;
    CHECK(storage_history(db, 0, &page) && page.count == 4 && page.more);
    CHECK(page.rows[0].bpm == 74 && page.rows[0].spo2 == 0);
    CHECK(storage_history(db, 1, &page) && page.count == 1 && !page.more);
    CHECK(page.rows[0].bpm == 70 && !storage_history(db, -1, &page));
    storage_close(db);
}

/* 在私有测试目录内复原 P3 表结构，验证首次备份和旧版无列名写入。 */
static void check_upgrade(const char *path)
{
    struct watch_preferences prefs;
    sqlite3 *db = storage_open(path, &prefs);
    CHECK(db);
    CHECK(sqlite3_exec(db, "DROP TABLE stats_day; DROP TABLE stats_pending;"
                       " DROP TABLE stats_settings; DROP TABLE menu_settings;",
                       NULL, NULL, NULL) == SQLITE_OK);
    storage_close(db);
    db = storage_open(path, &prefs);
    CHECK(db && prefs.timeout_seconds == 60 && scalar(db, "PRAGMA user_version") == 1);
    CHECK(prefs.menu_layout == 0);
    CHECK(scalar(db, "SELECT count(*) FROM health_records") == 4);
    CHECK(scalar(db, "SELECT sum(steps) FROM daily_activity") == 44);
    CHECK(sqlite3_exec(db, "INSERT INTO daily_activity VALUES('2001-01-01',6,1);"
                       "INSERT INTO pending_steps VALUES('legacy',3,4);",
                       NULL, NULL, NULL) == SQLITE_OK);
    storage_close(db);
    db = storage_open(path, &prefs);
    CHECK(db && scalar(db, "SELECT sum(steps) FROM daily_activity") == 50);
    storage_close(db);
    char pattern[192];
    snprintf(pattern, sizeof pattern, "%s.pre-stats-*", path);
    glob_t files = {0};
    CHECK(glob(pattern, 0, NULL, &files) == 0 && files.gl_pathc == 1);
    CHECK(sqlite3_open_v2(files.gl_pathv[0], &db, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK);
    CHECK(scalar(db, "SELECT sum(steps) FROM daily_activity") == 44);
    CHECK(scalar(db, "SELECT count(*) FROM sqlite_master WHERE name='stats_day'") == 0);
    CHECK(scalar(db, "SELECT count(*) FROM sqlite_master WHERE name='menu_settings'") == 0);
    storage_close(db);
    CHECK(unlink(files.gl_pathv[0]) == 0);
    globfree(&files);
}

int main(void)
{
    char dir[] = "/tmp/aiwatch-storage-XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char path[128];
    snprintf(path, sizeof path, "%s/test.db", dir);
    CHECK(setenv("TZ", "Asia/Shanghai", 1) == 0);
    tzset();
    check_dates_and_health(path);
    check_restart(path);
    check_menu_layout(path);
    puts("[PASS] Menu layouts: restart, rollback, legacy settings, fallback");
    check_statistics();
    check_upgrade(path);
    puts("[PASS] Stats: backup, goals, active time, week, history");
    CHECK(unlink(path) == 0);
    CHECK(rmdir(dir) == 0);
    puts("[PASS] Storage: settings, steps, midnight, clock sync, Health, restart");
    return EXIT_SUCCESS;
}
