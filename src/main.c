#include <stdio.h>
#include <time.h>

int main(void)
{
    /* 读取系统当前时间。time() 返回 (time_t)-1 表示读取失败。 */
    time_t now = time(NULL);
    if (now == (time_t)-1) {
        fputs("Could not read system time.\n", stderr);
        return 1;
    }

    /* 按进程当前时区，将时间戳转换为年月日和时分秒。 */
    const struct tm *local_time = localtime(&now);
    if (local_time == NULL) {
        fputs("Could not convert to local time.\n", stderr);
        return 1;
    }

    /* 将本地时间写成 YYYY-MM-DD HH:MM:SS 格式。 */
    char formatted_time[64];
    if (strftime(formatted_time, sizeof formatted_time,
                 "%Y-%m-%d %H:%M:%S", local_time) == 0) {
        fputs("Could not format local time.\n", stderr);
        return 1;
    }

    /* 输出时间并换行。返回 0 表示程序正常结束。 */
    puts(formatted_time);
    return 0;
}