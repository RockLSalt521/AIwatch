#define _POSIX_C_SOURCE 200809L
#include "app/data_manager.h"
#include "services/storage/storage_service.h"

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
        { .kind = STORE_STEPS, .uptime = 5, .steps = 2 },
        { .kind = STORE_STEPS, .uptime = 14, .steps = 6 },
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
    data_manager_settings(data, prefs);
    data_manager_steps(data, 3);
    data_manager_steps(data, 4);
    data_manager_health(data, 1, 0, 0);
    data_manager_health(data, 1, 76, 0);
    data_manager_health(data, 1, 0, 98);
    data_manager_health(data, 2, 0, 0);
    data_manager_stop(data);

    data = data_manager_start(&prefs);
    CHECK(data && prefs.timeout_seconds == 60 && prefs.volume_percent == 0);
    CHECK(!prefs.wrist.enabled && prefs.wrist.watch_normal == MOTION_AXIS_NEG_X);
    CHECK(data_manager_read(data).records == 3);
    data_manager_health(data, 1, 68, 0);
    data_manager_steps(data, 2);
    data_manager_stop(data);

    sqlite3 *db = storage_open(path, &prefs);
    CHECK(db && scalar(db, "SELECT count(*) FROM health_records") == 4);
    CHECK(scalar(db, "SELECT spo2 FROM health_records WHERE bpm=76") == 98);
    CHECK(scalar(db, "SELECT sum(steps) FROM daily_activity") == 44);
    storage_close(db);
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
    CHECK(unlink(path) == 0);
    CHECK(rmdir(dir) == 0);
    puts("[PASS] Storage: settings, steps, midnight, clock sync, Health, restart");
    return EXIT_SUCCESS;
}
