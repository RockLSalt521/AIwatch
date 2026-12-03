#ifndef AIWATCH_TIME_SERVICE_H
#define AIWATCH_TIME_SERVICE_H

#include <stdbool.h>
#include <time.h>

/* 读取进程当前时区的本地时间，成功时写入 local。 */
bool time_service_read_local(struct tm *local);

#endif