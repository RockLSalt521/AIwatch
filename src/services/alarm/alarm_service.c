#define _POSIX_C_SOURCE 200809L

#include "alarm_service.h"

bool alarm_service_set_time(struct alarm_service *alarm, unsigned int hour,
                            unsigned int minute)
{
    if (alarm->state != ALARM_DISABLED || hour >= 24 || minute >= 60) {
        return false;
    }
    alarm->hour = hour;
    alarm->minute = minute;
    return true;
}

static time_t next_alarm(const struct alarm_service *alarm, time_t now)
{
    struct tm local;
    if (now == (time_t)-1 || !localtime_r(&now, &local)) {
        return (time_t)-1;
    }

    /* 取严格晚于当前时刻的下一次整分。按日历进位，包含跨月和跨年。 */
    local.tm_hour = (int)alarm->hour;
    local.tm_min = (int)alarm->minute;
    local.tm_sec = 0;
    local.tm_isdst = -1;
    time_t due = mktime(&local);
    if (due != (time_t)-1 && due <= now) {
        ++local.tm_mday;
        local.tm_hour = (int)alarm->hour;
        local.tm_min = (int)alarm->minute;
        local.tm_isdst = -1;
        due = mktime(&local);
    }
    return due;
}

bool alarm_service_enable(struct alarm_service *alarm, time_t now)
{
    if (alarm->state != ALARM_DISABLED) {
        return false;
    }
    time_t due = next_alarm(alarm, now);
    if (due == (time_t)-1 || due <= now) {
        return false;
    }
    alarm->due = due;
    alarm->state = ALARM_ARMED;
    return true;
}

void alarm_service_disable(struct alarm_service *alarm)
{
    alarm->state = ALARM_DISABLED;
    alarm->due = 0;
}

bool alarm_service_is_today(const struct alarm_service *alarm, time_t now, bool *today)
{
    /* 未启用时预览下次时间，启用后始终以已锁定的目标为准。 */
    time_t due = alarm->state == ALARM_DISABLED ? next_alarm(alarm, now) : alarm->due;
    struct tm current, target;
    if (now == (time_t)-1 || due == (time_t)-1 ||
        !localtime_r(&now, &current) || !localtime_r(&due, &target)) {
        return false;
    }
    *today = current.tm_year == target.tm_year && current.tm_yday == target.tm_yday;
    return true;
}

bool alarm_service_poll(struct alarm_service *alarm, time_t now)
{
    /* 即使显示刷新跨过整秒也能触发，响铃后不会再次进入。 */
    if (alarm->state != ALARM_ARMED || now == (time_t)-1 || now < alarm->due) {
        return false;
    }
    alarm->state = ALARM_RINGING;
    return true;
}
