#define _POSIX_C_SOURCE 200809L
#include "storage_service.h"

#include <sqlite3.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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

/* 旧库扩展前使用 SQLite 快照，包含 WAL 中已提交的数据。备份只允许本人读取。 */
static bool backup_before_stats(sqlite3 *db, const char *path)
{
    char *file = sqlite3_mprintf("%s.pre-stats-XXXXXX", path);
    if (!file) {
        return false;
    }
    int fd = mkstemp(file);
    if (fd < 0) {
        sqlite3_free(file);
        return false;
    }
    close(fd);
    sqlite3 *dest = NULL;
    int rc = sqlite3_open_v2(file, &dest, SQLITE_OPEN_READWRITE, NULL);
    sqlite3_backup *copy = rc == SQLITE_OK ? sqlite3_backup_init(dest, "main", db, "main") : NULL;
    bool ok = copy && sqlite3_backup_step(copy, -1) == SQLITE_DONE;
    if (copy && sqlite3_backup_finish(copy) != SQLITE_OK) {
        ok = false;
    }
    sqlite3_stmt *check = NULL;
    ok = ok && sqlite3_prepare_v2(dest, "PRAGMA quick_check", -1, &check, NULL) == SQLITE_OK &&
         sqlite3_step(check) == SQLITE_ROW &&
         sqlite3_column_text(check, 0) != NULL &&
         strcmp((const char *)sqlite3_column_text(check, 0), "ok") == 0;
    sqlite3_finalize(check);
    sqlite3_close(dest);
    if (ok) {
        fprintf(stderr, "Storage: P3 backup %s\n", file);
    } else {
        unlink(file);
    }
    sqlite3_free(file);
    return ok;
}

/* P3 只识别 user_version=1，并依赖原表列数。扩展表单独记录版本，兼容旧程序。 */
static bool ensure_statistics(sqlite3 *db, const char *path, bool existing)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "SELECT 1 FROM sqlite_master WHERE type='table' AND name='stats_settings'";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return false;
    }
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc == SQLITE_ROW) {
        stmt = NULL;
        sql = "SELECT goal FROM stats_settings WHERE id=1 AND revision=1";
        bool ok = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
                  sqlite3_step(stmt) == SQLITE_ROW &&
                  statistics_valid_goal((unsigned)sqlite3_column_int(stmt, 0));
        sqlite3_finalize(stmt);
        return ok;
    }
    if (rc != SQLITE_DONE || (existing && !backup_before_stats(db, path))) {
        return false;
    }
    return execute(db,
        "BEGIN IMMEDIATE;"
        "CREATE TABLE stats_settings(id INTEGER PRIMARY KEY CHECK(id=1),"
        " revision INTEGER NOT NULL,goal INTEGER NOT NULL CHECK(goal BETWEEN 500 AND 30000"
        " AND goal%%500=0));"
        "INSERT INTO stats_settings VALUES(1,1,%d);"
        "CREATE TABLE stats_day(day TEXT PRIMARY KEY NOT NULL,goal INTEGER NOT NULL,"
        " active_ms INTEGER NOT NULL DEFAULT 0 CHECK(active_ms>=0),"
        " notified INTEGER NOT NULL DEFAULT 0 CHECK(notified IN(0,1)));"
        "CREATE TABLE stats_pending(boot_id TEXT NOT NULL,uptime INTEGER NOT NULL,"
        " active_ms INTEGER NOT NULL,PRIMARY KEY(boot_id,uptime));"
        "COMMIT;", GOAL_DEFAULT);
}

/* 在 P3 快照之后再建独立表。旧程序仍可读写原 settings，回退不丢布局。 */
static bool load_menu_layout(sqlite3 *db, struct watch_preferences *prefs)
{
    if (!execute(db, "CREATE TABLE IF NOT EXISTS menu_settings("
                     " id INTEGER PRIMARY KEY CHECK(id=1),"
                     " menu_layout INTEGER NOT NULL CHECK(menu_layout IN(0,1,2)))")) {
        return false;
    }
    sqlite3_stmt *stmt = NULL;
    const char *sql = "SELECT menu_layout FROM menu_settings WHERE id=1";
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc == SQLITE_OK) rc = sqlite3_step(stmt);
    /* 首次使用、空行或未知编号均回到星轨，且不覆盖其他偏好。 */
    prefs->menu_layout = 0;
    if (rc == SQLITE_ROW && sqlite3_column_type(stmt, 0) == SQLITE_INTEGER) {
        int64_t layout = sqlite3_column_int64(stmt, 0);
        if (layout >= 0 && layout <= 2) prefs->menu_layout = (unsigned)layout;
    }
    sqlite3_finalize(stmt);
    return rc == SQLITE_ROW || rc == SQLITE_DONE;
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
    const bool existing = version == 1;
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
    if (version == 1 && load_preferences(db, prefs) &&
        ensure_statistics(db, path, existing) && load_menu_layout(db, prefs)) {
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
        "INSERT INTO stats_day(day,goal,active_ms)"
        " SELECT date(%lld+uptime,'unixepoch','localtime'),"
        " (SELECT goal FROM stats_settings),sum(active_ms)"
        " FROM stats_pending WHERE boot_id=%Q GROUP BY 1"
        " ON CONFLICT(day) DO UPDATE SET active_ms=active_ms+excluded.active_ms;"
        "DELETE FROM stats_pending WHERE boot_id=%Q;"
        "UPDATE health_records SET measured_at=%lld+uptime,updated_at=%lld+last_uptime,"
        " pending_boot=NULL WHERE pending_boot=%Q",
        origin, origin, clock->boot_id, clock->boot_id,
        origin, clock->boot_id, clock->boot_id, origin, origin, clock->boot_id);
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
        if (!execute(db,
            "UPDATE settings SET timeout_seconds=%u,volume_percent=nullif(%d,-1),"
            " wrist_enabled=%d,screen_axis=%d,updated_at=nullif(%lld,0) WHERE id=1",
            p->timeout_seconds, p->volume_percent, (int)p->wrist.enabled,
            (int)p->wrist.watch_normal, at) || sqlite3_changes(db) != 1) {
            return false;
        }
        /* 非法编号不应阻塞同批次的设置和计步。普通调音量等操作不重写布局。 */
        if (p->menu_layout > 2) return true;
        return execute(db,
            "INSERT INTO menu_settings(id,menu_layout) VALUES(1,%u)"
            " ON CONFLICT(id) DO UPDATE SET menu_layout=excluded.menu_layout"
            " WHERE menu_layout IS NOT excluded.menu_layout", p->menu_layout);
    }
    case STORE_GOAL:
        /* 仅修改当前日期和以后的默认值，过去的目标及达标标记保留。 */
        return at && statistics_valid_goal(event->goal) && execute(db,
            "UPDATE stats_settings SET goal=%u WHERE id=1;"
            "INSERT INTO stats_day(day,goal) VALUES(date(%lld,'unixepoch','localtime'),%u)"
            " ON CONFLICT(day) DO UPDATE SET goal=excluded.goal",
            event->goal, at, event->goal);
    case STORE_STEPS:
        if (!at) {
            return execute(db,
                "INSERT INTO pending_steps VALUES(%Q,%lld,%u)"
                " ON CONFLICT(boot_id,uptime) DO UPDATE SET steps=steps+excluded.steps;"
                "INSERT INTO stats_pending VALUES(%Q,%lld,%u)"
                " ON CONFLICT(boot_id,uptime) DO UPDATE SET active_ms=active_ms+excluded.active_ms",
                clock->boot_id, uptime, event->steps, clock->boot_id, uptime, event->active_ms);
        }
        return execute(db,
            "INSERT INTO daily_activity VALUES(date(%lld,'unixepoch','localtime'),%u,%lld)"
            " ON CONFLICT(day) DO UPDATE SET steps=steps+excluded.steps,"
            " updated_at=excluded.updated_at;"
            "INSERT INTO stats_day(day,goal,active_ms)"
            " VALUES(date(%lld,'unixepoch','localtime'),(SELECT goal FROM stats_settings),%u)"
            " ON CONFLICT(day) DO UPDATE SET active_ms=active_ms+excluded.active_ms",
            at, event->steps, at, at, event->active_ms);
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

/* 按本地日历生成连续七天，跨月、跨年及夏令时均不按固定秒数倒推。 */
static bool load_week(sqlite3 *db, int64_t now, struct storage_snapshot *out)
{
    const char *sql =
        "WITH RECURSIVE days(d,i) AS ("
        " SELECT date(?1,'unixepoch','localtime','-6 days'),0"
        " UNION ALL SELECT date(d,'+1 day'),i+1 FROM days WHERE i<6)"
        " SELECT d,strftime('%w',d),coalesce(a.steps,CASE WHEN s.day IS NULL THEN -1 ELSE 0 END),"
        " coalesce(s.goal,0),coalesce(s.active_ms,-1)"
        " FROM days LEFT JOIN daily_activity a ON a.day=d"
        " LEFT JOIN stats_day s ON s.day=d ORDER BY i";
    sqlite3_stmt *stmt = NULL;
    bool ok = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
              sqlite3_bind_int64(stmt, 1, now) == SQLITE_OK;
    for (int i = 0; ok && i < STATS_DAYS; ++i) {
        if (sqlite3_step(stmt) != SQLITE_ROW || sqlite3_column_bytes(stmt, 0) != 10) {
            ok = false;
            break;
        }
        struct stats_day *day = &out->week[i];
        memcpy(day->date, sqlite3_column_text(stmt, 0), 10);
        day->date[10] = 0;
        day->weekday = (unsigned)sqlite3_column_int(stmt, 1);
        day->steps = sqlite3_column_int64(stmt, 2);
        day->goal = (unsigned)sqlite3_column_int(stmt, 3);
        day->active_ms = sqlite3_column_int64(stmt, 4);
        /* P3 只有历史步数，不能倒推当时的目标或步行时长。 */
        bool legacy = i != STATS_TODAY && !day->goal && day->active_ms < 0;
        ok = day->weekday < 7 && (legacy || statistics_valid_goal(day->goal));
    }
    sqlite3_finalize(stmt);
    out->today = out->week[STATS_TODAY].steps;
    return ok;
}

/* 只多读一条判断是否还有下一页。同秒记录按写入顺序稳定排序。 */
bool storage_history(sqlite3 *db, int64_t page, struct health_page *result)
{
    if (page < 0 || page > INT64_MAX / HISTORY_PAGE_SIZE) {
        return false;
    }
    const char *sql = "SELECT measured_at,bpm,spo2 FROM health_records"
                      " ORDER BY measured_at DESC,rowid DESC LIMIT ?1 OFFSET ?2";
    sqlite3_stmt *stmt = NULL;
    bool ok = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
              sqlite3_bind_int(stmt, 1, HISTORY_PAGE_SIZE + 1) == SQLITE_OK &&
              sqlite3_bind_int64(stmt, 2, page * HISTORY_PAGE_SIZE) == SQLITE_OK;
    struct health_page next = { .index = page };
    while (ok) {
        int rc = sqlite3_step(stmt);
        if (rc != SQLITE_ROW) {
            ok = rc == SQLITE_DONE;
            break;
        }
        if (next.count == HISTORY_PAGE_SIZE) {
            next.more = true;
            break;
        }
        next.rows[next.count++] = (struct health_entry){
            .measured_at = sqlite3_column_int64(stmt, 0),
            .bpm = (unsigned)sqlite3_column_int(stmt, 1),
            .spo2 = (unsigned)sqlite3_column_int(stmt, 2),
        };
    }
    sqlite3_finalize(stmt);
    if (ok) {
        *result = next;
    }
    return ok;
}

bool storage_flush(sqlite3 *db, const struct storage_clock *clock,
                   const struct storage_event *events, size_t count,
                   bool reconcile, int64_t now, struct storage_snapshot *result)
{
    if (!execute(db, count || reconcile || now ? "BEGIN IMMEDIATE" : "BEGIN")) {
        return false;
    }
    bool ok = !reconcile || (clock->boot_epoch && reconcile_clock(db, clock));
    for (size_t i = 0; ok && i < count; ++i) {
        ok = save_event(db, clock, &events[i]);
    }

    struct storage_snapshot next = { .today = -1 };
    if (ok && now) {
        /* 有过采样机会的当日即使零步也保留，未开机日期则为空。 */
        ok = execute(db, "INSERT INTO stats_day(day,goal)"
                     " VALUES(date(%lld,'unixepoch','localtime'),(SELECT goal FROM stats_settings))"
                     " ON CONFLICT(day) DO NOTHING", (long long)now) &&
             load_week(db, now, &next);
        const struct stats_day *today = &next.week[STATS_TODAY];
        if (ok && today->steps >= today->goal) {
            /* 与达标的步数一起提交，重启及修改目标不会重复发出提醒。 */
            ok = execute(db, "UPDATE stats_day SET notified=1 WHERE day=%Q AND notified=0",
                         today->date);
            next.notify_goal = ok && sqlite3_changes(db) == 1;
        }
    }
    if (ok) {
        sqlite3_stmt *stmt = NULL;
        ok = sqlite3_prepare_v2(db, "SELECT count(*) FROM health_records", -1,
                                &stmt, NULL) == SQLITE_OK && sqlite3_step(stmt) == SQLITE_ROW;
        if (ok) {
            next.records = sqlite3_column_int64(stmt, 0);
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
