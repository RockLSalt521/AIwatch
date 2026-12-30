#define _GNU_SOURCE
#include "data_manager.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/timex.h>
#include <time.h>
#include <unistd.h>

#define STORAGE_DIR "/var/lib/aiwatch"
enum { MAX_EVENTS = 256, FLUSH_SECONDS = 15 };

struct data_manager {
    struct sqlite3 *db;
    pthread_t thread;
    pthread_mutex_t mutex;
    pthread_cond_t changed;
    struct storage_clock clock;
    struct storage_snapshot saved;
    struct health_page history;
    int64_t history_request;
    int64_t history_retry;
    struct storage_event pending[MAX_EVENTS];
    size_t count;
    size_t writing;
    int day;
    uint64_t last_contact;
    bool urgent;
    bool stopping;
    bool failed;
    bool overflow;
};

static int64_t uptime_seconds(void)
{
    struct timespec ts;
    return clock_gettime(CLOCK_BOOTTIME, &ts) == 0 ? ts.tv_sec : 0;
}

static int local_day(time_t now)
{
    struct tm date;
    if (now <= 0 || localtime_r(&now, &date) == NULL) {
        return 0;
    }
    return (date.tm_year + 1900) * 1000 + date.tm_yday;
}

static bool clock_ready(time_t now)
{
    struct timex status = {0};
    const char *manual = getenv("AIWATCH_TRUST_CLOCK");
    return now >= 1704067200 &&
           ((manual && strcmp(manual, "1") == 0) ||
            (adjtimex(&status) >= 0 && !(status.status & STA_UNSYNC)) ||
            access("/run/systemd/timesync/synchronized", F_OK) == 0);
}

static bool init_identity(struct storage_clock *clock)
{
    FILE *file = fopen("/proc/sys/kernel/random/boot_id", "r");
    if (!file) {
        return false;
    }
    bool ok = fscanf(file, "%36[0-9a-f-]", clock->boot_id) == 1 &&
              strlen(clock->boot_id) == 36;
    fclose(file);

    /* 不同进程的接触序号可以重复，记录 ID 还要包含随机会话前缀。 */
    unsigned char bytes[16];
    if (!ok || getrandom(bytes, sizeof bytes, 0) != (ssize_t)sizeof bytes) {
        return false;
    }
    for (size_t i = 0; i < sizeof bytes; ++i) {
        snprintf(clock->session + 2 * i, 3, "%02x", (unsigned)bytes[i]);
    }
    return true;
}

static const char *database_path(void)
{
    const char *path = getenv("AIWATCH_DB_PATH");
    if (path && *path) {
        return *path == '/' ? path : NULL;
    }
    struct stat st;
    if ((mkdir(STORAGE_DIR, 0700) != 0 && errno != EEXIST) ||
        lstat(STORAGE_DIR, &st) != 0 || !S_ISDIR(st.st_mode) ||
        st.st_uid != geteuid() || (st.st_mode & 0077) != 0) {
        return NULL;
    }
    return STORAGE_DIR "/aiwatch.db";
}

static bool enqueue(struct data_manager *data, struct storage_event event)
{
    if (!data) {
        return false;
    }
    pthread_mutex_lock(&data->mutex);
    event.uptime = uptime_seconds();
    event.timestamp = data->clock.boot_epoch ? time(NULL) : 0;
    if (event.kind == STORE_GOAL && (!event.timestamp || data->failed || data->overflow)) {
        pthread_mutex_unlock(&data->mutex);
        return false;
    }

    /* 达标时提前提交，正常步行仍按原来的批量周期写盘。 */
    if (event.kind == STORE_STEPS && data->saved.today >= 0 &&
        local_day(event.timestamp) == data->day) {
        int64_t total = data->saved.today;
        unsigned goal = data->saved.week[STATS_TODAY].goal;
        for (size_t i = 0; i < data->count; ++i) {
            const struct storage_event *queued = &data->pending[i];
            if (queued->kind == STORE_STEPS && local_day(queued->timestamp) == data->day) {
                total += queued->steps;
            }
        }
        if (total < goal && total + event.steps >= goal) {
            data->urgent = true;
            pthread_cond_signal(&data->changed);
        }
    }

    /* 写入中的前缀不可修改。合并相同日期的步数和重复设置，保留跨日边界。 */
    for (size_t i = data->count; i > data->writing; --i) {
        struct storage_event *old = &data->pending[i - 1];
        if (old->kind != event.kind) {
            continue;
        }
        if (event.kind == STORE_STEPS) {
            bool same_day = event.timestamp && old->timestamp &&
                            local_day(event.timestamp) == local_day(old->timestamp);
            if (same_day || (!event.timestamp && !old->timestamp &&
                             event.uptime == old->uptime)) {
                old->steps += event.steps;
                old->active_ms += event.active_ms;
                old->timestamp = event.timestamp;
                pthread_mutex_unlock(&data->mutex);
                return true;
            }
        } else if (event.kind == STORE_SETTINGS ||
                   (event.kind == STORE_GOAL &&
                    local_day(event.timestamp) == local_day(old->timestamp))) {
            *old = event;
            pthread_mutex_unlock(&data->mutex);
            return true;
        }
        break;
    }
    if (data->count == MAX_EVENTS) {
        if (!data->overflow) {
            fprintf(stderr, "Storage queue full, new data may be lost\n");
        }
        data->overflow = true;
        pthread_mutex_unlock(&data->mutex);
        return false;
    }
    data->pending[data->count++] = event;
    bool urgent = event.kind == STORE_SETTINGS || event.kind == STORE_GOAL;
    if (event.kind == STORE_HEALTH) {
        urgent = event.health.contact != data->last_contact || event.health.spo2 != 0;
        data->last_contact = event.health.contact;
    }
    if (urgent) {
        data->urgent = true;
        pthread_cond_signal(&data->changed);
    }
    pthread_mutex_unlock(&data->mutex);
    return true;
}

void data_manager_steps(struct data_manager *data, uint32_t steps, uint32_t active_ms)
{
    if (steps) {
        enqueue(data, (struct storage_event){
            .kind = STORE_STEPS, .steps = steps, .active_ms = active_ms,
        });
    }
}

bool data_manager_goal(struct data_manager *data, unsigned goal)
{
    return statistics_valid_goal(goal) &&
           enqueue(data, (struct storage_event){ .kind = STORE_GOAL, .goal = goal });
}

bool data_manager_take_goal(struct data_manager *data)
{
    if (!data) {
        return false;
    }
    pthread_mutex_lock(&data->mutex);
    bool show = data->saved.notify_goal && data->day == local_day(time(NULL));
    if (show) {
        data->saved.notify_goal = false;
    }
    pthread_mutex_unlock(&data->mutex);
    return show;
}

bool data_manager_history(struct data_manager *data, int64_t page, struct health_page *out)
{
    if (!data || page < 0) {
        return false;
    }
    pthread_mutex_lock(&data->mutex);
    bool ready = page == data->history.index &&
                 (!data->history.unavailable || uptime_seconds() < data->history_retry);
    if (ready) {
        *out = data->history;
    } else if (data->history_request != page) {
        data->history_request = page;
        pthread_cond_signal(&data->changed);
    }
    pthread_mutex_unlock(&data->mutex);
    return ready;
}

void data_manager_settings(struct data_manager *data, struct watch_preferences prefs)
{
    enqueue(data, (struct storage_event){ .kind = STORE_SETTINGS, .prefs = prefs });
}

void data_manager_health(struct data_manager *data, uint64_t contact,
                         unsigned bpm, unsigned spo2)
{
    if (contact && (bpm || spo2) && bpm <= 255 && spo2 <= 100) {
        enqueue(data, (struct storage_event){
            .kind = STORE_HEALTH, .health = { contact, bpm, spo2 },
        });
    }
}

struct storage_snapshot data_manager_read(struct data_manager *data)
{
    struct storage_snapshot result = { .today = -1, .records = -1 };
    if (data) {
        pthread_mutex_lock(&data->mutex);
        if (!data->failed && !data->overflow) {
            result = data->saved;
            /* 今日显示包含尚未提交的增量。已保存条数只取事务提交后的值。 */
            for (size_t i = 0; result.today >= 0 && i < data->count; ++i) {
                const struct storage_event *event = &data->pending[i];
                if (local_day(event->timestamp) != data->day) {
                    continue;
                }
                struct stats_day *today = &result.week[STATS_TODAY];
                if (event->kind == STORE_STEPS) {
                    result.today += event->steps;
                    today->steps = result.today;
                    today->active_ms += event->active_ms;
                } else if (event->kind == STORE_GOAL) {
                    today->goal = event->goal;
                }
            }
        }
        pthread_mutex_unlock(&data->mutex);
    }
    return result;
}

static void *write_data(void *context)
{
    (void)pthread_setname_np(pthread_self(), "aw-storage");
    struct data_manager *data = context;
    int64_t next_flush = uptime_seconds() + FLUSH_SECONDS;
    int64_t retry = 0;
    bool reconcile = false;
    pthread_mutex_lock(&data->mutex);
    for (;;) {
        const int64_t uptime = uptime_seconds();
        const time_t wall = time(NULL);
        if (!data->clock.boot_epoch && clock_ready(wall)) {
            data->clock.boot_epoch = wall - uptime;
            reconcile = true;
        }
        const time_t now = data->clock.boot_epoch ? wall : 0;
        const int day = local_day(now);
        const bool stopping = data->stopping;
        bool due = data->urgent || reconcile || day != data->day ||
                   (data->count && uptime >= next_flush);
        /* 健康历史按需读取一页，不持锁访问 SQLite，也不因翻页触发写盘。 */
        if (!stopping && !due && data->history_request >= 0) {
            const int64_t page = data->history_request;
            pthread_mutex_unlock(&data->mutex);
            struct health_page result;
            bool loaded = storage_history(data->db, page, &result);
            pthread_mutex_lock(&data->mutex);
            if (data->history_request == page) {
                data->history_request = -1;
                if (loaded) {
                    data->history = result;
                } else {
                    data->history = (struct health_page){ .index = page, .unavailable = true };
                    data->history_retry = uptime + 3;
                }
            }
            continue;
        }
        if (!stopping && (!due || uptime < retry)) {
            struct timespec wake;
            clock_gettime(CLOCK_MONOTONIC, &wake);
            ++wake.tv_sec;
            pthread_cond_clockwait(&data->changed, &data->mutex, CLOCK_MONOTONIC, &wake);
            continue;
        }

        /* 仅此线程访问数据库。写盘时释放锁，采样线程仍能在队尾追加。 */
        const size_t n = data->writing = data->count;
        data->urgent = false;
        pthread_mutex_unlock(&data->mutex);
        struct storage_snapshot snapshot;
        bool ok = storage_flush(data->db, &data->clock, data->pending, n,
                                reconcile, now, &snapshot);
        /* 退出时也允许短暂的数据库占用，限制重试次数以免卡住关机。 */
        for (unsigned attempt = 0; stopping && !ok && attempt < 2; ++attempt) {
            const struct timespec pause = { .tv_nsec = 100000000L };
            nanosleep(&pause, NULL);
            ok = storage_flush(data->db, &data->clock, data->pending, n,
                               reconcile, now, &snapshot);
        }
        pthread_mutex_lock(&data->mutex);
        if (ok) {
            bool invalidate = reconcile;
            for (size_t i = 0; i < n; ++i) {
                invalidate |= data->pending[i].kind == STORE_HEALTH;
            }
            if (invalidate) {
                data->history.index = -1;
            }
            /* 熄屏时保留当天的达标提示，等待下一次亮屏。 */
            if (day == data->day && data->saved.notify_goal &&
                snapshot.today >= snapshot.week[STATS_TODAY].goal) {
                snapshot.notify_goal = true;
            }
            data->count -= n;
            memmove(data->pending, data->pending + n, data->count * sizeof *data->pending);
            data->saved = snapshot;
            data->day = day;
            next_flush = uptime + FLUSH_SECONDS;
            reconcile = false;
        } else {
            fprintf(stderr, "Storage write failed, %s events: %zu\n",
                    stopping ? "unsaved" : "pending", n);
            data->urgent = true;
            retry = uptime + 3;
        }
        data->failed = !ok;
        data->writing = 0;
        if (stopping) {
            break;
        }
    }
    pthread_mutex_unlock(&data->mutex);
    return NULL;
}

struct data_manager *data_manager_start(struct watch_preferences *prefs)
{
    const char *path = database_path();
    struct data_manager *data = calloc(1, sizeof *data);
    if (!data || !path || !init_identity(&data->clock)) {
        goto fail;
    }
    data->history_request = -1;
    data->history.index = -1;
    data->db = storage_open(path, prefs);
    if (!data->db) {
        goto fail;
    }
    time_t now = time(NULL);
    if (clock_ready(now)) {
        data->clock.boot_epoch = now - uptime_seconds();
    } else {
        now = 0;
        fputs("Storage: waiting for clock synchronization\n", stderr);
    }
    data->day = local_day(now);
    if (!storage_flush(data->db, &data->clock, NULL, 0, now != 0, now, &data->saved) ||
        pthread_mutex_init(&data->mutex, NULL) != 0) {
        goto fail;
    }
    if (pthread_cond_init(&data->changed, NULL) != 0) {
        pthread_mutex_destroy(&data->mutex);
        goto fail;
    }
    if (pthread_create(&data->thread, NULL, write_data, data) != 0) {
        pthread_cond_destroy(&data->changed);
        pthread_mutex_destroy(&data->mutex);
        goto fail;
    }
    fprintf(stderr, "Storage: %s\n", path);
    return data;

fail:
    if (data) {
        storage_close(data->db);
        free(data);
    }
    fputs("Storage offline, continuing in memory\n", stderr);
    return NULL;
}

void data_manager_stop(struct data_manager *data)
{
    if (!data) {
        return;
    }
    pthread_mutex_lock(&data->mutex);
    data->stopping = true;
    pthread_cond_signal(&data->changed);
    pthread_mutex_unlock(&data->mutex);
    pthread_join(data->thread, NULL);
    pthread_cond_destroy(&data->changed);
    pthread_mutex_destroy(&data->mutex);
    storage_close(data->db);
    free(data);
}
