#define _POSIX_C_SOURCE 200809L

#include "time_service.h"

bool time_service_read_local(struct tm *local)
{
    const time_t now = time(NULL);

    /* 系统时间读取成功后，再转换为当前时区的本地时间。 */
    return now != (time_t)-1 && localtime_r(&now, local) != NULL;
}