#define _POSIX_C_SOURCE 200809L
#include "storage_service.h"

#include <sqlite3.h>
#include <stdarg.h>
#include <stdio.h>

static const char schema[] =
    "BEGIN IMMEDIATE;"
    "CREATE TABLE settings("
    " id INTEGER PRIMARY KEY CHECK(id=1),"
    " device_id TEXT NOT NULL DEFAULT(lower(hex(randomblob(16)))),"
    " timeout_seconds INTEGER NOT NULL DEFAULT 30 CHECK(timeout_seconds IN(15,30,60)),"
    " volume_percent INTEGER CHECK(volume_percent BETWEEN 0 AND 100),"
    " wrist_enabled INTEGER NOT NULL DEFAULT 1 CHECK(wrist_enabled IN(0,1)),"
    " screen_axis INTEGER NOT NULL DEFAULT 4 CHECK(screen_axis BETWEEN 0 AND 5),"
    " updated_at INTEGER);"
    "INSERT INTO settings(id) VALUES(1);"
    "CREATE TABLE daily_activity("
    " day TEXT PRIMARY KEY NOT NULL, steps INTEGER NOT NULL CHECK(steps>=0),"
    " updated_at INTEGER NOT NULL);"
    "CREATE TABLE pending_steps("
    " boot_id TEXT NOT NULL, uptime INTEGER NOT NULL, steps INTEGER NOT NULL,"
    " PRIMARY KEY(boot_id,uptime));"
    "CREATE TABLE health_records("
    " record_id TEXT PRIMARY KEY NOT NULL, measured_at INTEGER, updated_at INTEGER,"
    " bpm INTEGER CHECK(bpm BETWEEN 1 AND 255),"
    " spo2 INTEGER CHECK(spo2 BETWEEN 1 AND 100),"
    " pending_boot TEXT, uptime INTEGER, last_uptime INTEGER,"
    " CHECK(bpm IS NOT NULL OR spo2 IS NOT NULL));"
    "CREATE INDEX health_time ON health_records(measured_at);"
    "PRAGMA user_version=1; COMMIT;";

/* SQL 模板均为内部常量，字符串统一由 SQLite 的 %Q 转义。 */
static bool execute(sqlite3 *db, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    char *sql = sqlite3_vmprintf(format, args);
    va_end(args);
    if (sql == NULL) {
        return false;
    }
    int rc = sqlite3_exec(db, sql, NULL, NULL, NULL);
    sqlite3_free(sql);
    return rc == SQLITE_OK;
}

static bool load_preferences(sqlite3 *db, struct watch_preferences *prefs)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "SELECT timeout_seconds,coalesce(volume_percent,-1),"
                      " wrist_enabled,screen_axis FROM settings WHERE id=1";
    bool ok = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
              sqlite3_step(stmt) == SQLITE_ROW;
    if (ok) {
        int timeout = sqlite3_column_int(stmt, 0);
        int volume = sqlite3_column_int(stmt, 1);
        int enabled = sqlite3_column_int(stmt, 2);
        int axis = sqlite3_column_int(stmt, 3);
        ok = (timeout == 15 || timeout == 30 || timeout == 60) &&
             volume >= -1 && volume <= 100 && (enabled == 0 || enabled == 1) &&
             axis >= MOTION_AXIS_POS_X && axis <= MOTION_AXIS_NEG_Z;
        if (ok) {
            *prefs = (struct watch_preferences){
                .timeout_seconds = (unsigned)timeout, .volume_percent = volume,
                .wrist = { .enabled = enabled, .watch_normal = (enum motion_axis)axis },
            };
        }
    }
    sqlite3_finalize(stmt);
    return ok;
}

struct sqlite3 *storage_open(const char *path, struct watch_preferences *prefs)
{
    sqlite3 *db = NULL;
    int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
#ifdef SQLITE_OPEN_NOFOLLOW
    flags |= SQLITE_OPEN_NOFOLLOW;
#endif
    int rc = sqlite3_open_v2(path, &db, flags, NULL);
    sqlite3_stmt *stmt = NULL;
    int version = -1;
    if (rc == SQLITE_OK && sqlite3_busy_timeout(db, 350) == SQLITE_OK &&
        sqlite3_prepare_v2(db, "PRAGMA user_version", -1, &stmt, NULL) == SQLITE_OK &&
        sqlite3_step(stmt) == SQLITE_ROW) {
        version = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    /* 仅为空库建表。损坏或来自更新版本的库一律保留原文件。 */
    if (version == 0) {
        stmt = NULL;
        bool empty = sqlite3_prepare_v2(db, "SELECT 1 FROM sqlite_master LIMIT 1",
                                        -1, &stmt, NULL) == SQLITE_OK &&
                     sqlite3_step(stmt) == SQLITE_DONE;
        sqlite3_finalize(stmt);
        if (empty && execute(db, schema)) {
            version = 1;
        }
    }
    if (version == 1 &&
        load_preferences(db, prefs)) {
        return db;
    }
    fprintf(stderr, "Storage open failed (%s, schema %d): %s\n",
            path, version, sqlite3_errmsg(db));
    sqlite3_close(db);
    return NULL;
}

void storage_close(struct sqlite3 *db)
{
    sqlite3_close(db);
}

/* 只校正同一内核启动周期的离线数据，不能拿今天的时间推算上次开机。 */
static bool reconcile_clock(sqlite3 *db, const struct storage_clock *clock)
{
    const long long origin = clock->boot_epoch;
    return execute(db,
        "INSERT INTO daily_activity(day,steps,updated_at)"
        " SELECT date(%lld+uptime,'unixepoch','localtime'),sum(steps),%lld+max(uptime)"
        " FROM pending_steps WHERE boot_id=%Q GROUP BY 1"
        " ON CONFLICT(day) DO UPDATE SET steps=steps+excluded.steps,"
        " updated_at=max(updated_at,excluded.updated_at);"
        "DELETE FROM pending_steps WHERE boot_id=%Q;"
        "UPDATE health_records SET measured_at=%lld+uptime,updated_at=%lld+last_uptime,"
        " pending_boot=NULL WHERE pending_boot=%Q",
        origin, origin, clock->boot_id, clock->boot_id, origin, origin, clock->boot_id);
}

static bool save_event(sqlite3 *db, const struct storage_clock *clock,
                       const struct storage_event *event)
{
    const long long uptime = event->uptime;
    long long at = event->timestamp;
    if (!at && clock->boot_epoch) {
        at = clock->boot_epoch + uptime;
    }
    switch (event->kind) {
    case STORE_SETTINGS: {
        const struct watch_preferences *p = &event->prefs;
        return execute(db,
            "UPDATE settings SET timeout_seconds=%u,volume_percent=nullif(%d,-1),"
            " wrist_enabled=%d,screen_axis=%d,updated_at=nullif(%lld,0) WHERE id=1",
            p->timeout_seconds, p->volume_percent, (int)p->wrist.enabled,
            (int)p->wrist.watch_normal, at) && sqlite3_changes(db) == 1;
    }
    case STORE_STEPS:
        if (!at) {
            return execute(db,
                "INSERT INTO pending_steps VALUES(%Q,%lld,%u)"
                " ON CONFLICT(boot_id,uptime) DO UPDATE SET steps=steps+excluded.steps",
                clock->boot_id, uptime, event->steps);
        }
        return execute(db,
            "INSERT INTO daily_activity VALUES(date(%lld,'unixepoch','localtime'),%u,%lld)"
            " ON CONFLICT(day) DO UPDATE SET steps=steps+excluded.steps,"
            " updated_at=excluded.updated_at", at, event->steps, at);
    case STORE_HEALTH:
        /* 同一接触内分别更新两个有效值。缺测不会覆盖上一次的有效读数。 */
        return execute(db,
            "INSERT INTO health_records(record_id,measured_at,updated_at,bpm,spo2,"
            " pending_boot,uptime,last_uptime)"
            " VALUES(%Q||'%016llx',nullif(%lld,0),nullif(%lld,0),nullif(%u,0),"
            " nullif(%u,0),%Q,%lld,%lld)"
            " ON CONFLICT(record_id) DO UPDATE SET bpm=coalesce(excluded.bpm,bpm),"
            " spo2=coalesce(excluded.spo2,spo2),updated_at=excluded.updated_at,"
            " last_uptime=excluded.last_uptime",
            clock->session, (unsigned long long)event->health.contact, at, at,
            event->health.bpm, event->health.spo2,
            at ? (const char *)NULL : clock->boot_id, uptime, uptime);
    }
    return false;
}

bool storage_flush(sqlite3 *db, const struct storage_clock *clock,
                   const struct storage_event *events, size_t count,
                   bool reconcile, int64_t now, struct storage_snapshot *result)
{
    if (!execute(db, count || reconcile ? "BEGIN IMMEDIATE" : "BEGIN")) {
        return false;
    }
    bool ok = !reconcile || (clock->boot_epoch && reconcile_clock(db, clock));
    for (size_t i = 0; ok && i < count; ++i) {
        ok = save_event(db, clock, &events[i]);
    }

    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT coalesce((SELECT steps FROM daily_activity WHERE day="
        " date(?1,'unixepoch','localtime')),0),(SELECT count(*) FROM health_records)";
    struct storage_snapshot next = {0};
    if (ok) {
        ok = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
             sqlite3_bind_int64(stmt, 1, now) == SQLITE_OK &&
             sqlite3_step(stmt) == SQLITE_ROW;
        if (ok) {
            next.today = now ? sqlite3_column_int64(stmt, 0) : -1;
            next.records = sqlite3_column_int64(stmt, 1);
        }
        sqlite3_finalize(stmt);
    }
    if (!ok || !execute(db, "COMMIT")) {
        fprintf(stderr, "Storage transaction failed: %s\n", sqlite3_errmsg(db));
        execute(db, "ROLLBACK");
        return false;
    }
    *result = next;
    return true;
}
