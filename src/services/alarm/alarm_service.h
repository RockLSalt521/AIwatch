#ifndef AIWATCH_ALARM_SERVICE_H
#define AIWATCH_ALARM_SERVICE_H

#include <stdbool.h>
#include <time.h>

enum alarm_state {
    ALARM_DISABLED,
    ALARM_ARMED,
    ALARM_RINGING,
};

/* 单次闹钟只由应用主线程操作，离开页面不改变状态。 */
struct alarm_service {
    enum alarm_state state;
    unsigned int hour;
    unsigned int minute;
    time_t due;
};

bool alarm_service_set_time(struct alarm_service *alarm, unsigned int hour,
                            unsigned int minute);
bool alarm_service_enable(struct alarm_service *alarm, time_t now);
void alarm_service_disable(struct alarm_service *alarm);
bool alarm_service_is_today(const struct alarm_service *alarm, time_t now, bool *today);
/* 仅在从等待切换到响铃的那一次返回 true。 */
bool alarm_service_poll(struct alarm_service *alarm, time_t now);

#endif
