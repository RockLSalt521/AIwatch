#include <stdio.h>
#include <time.h>

int main(void)
{
    time_t now = time(NULL);
    if (now == (time_t)-1) {
        fputs("Could not read system time.\n", stderr);
        return 1;
    }

    const struct tm *local_time = localtime(&now);
    if (local_time == NULL) {
        fputs("Could not convert to local time.\n", stderr);
        return 1;
    }

    char formatted_time[64];
    if (strftime(formatted_time, sizeof formatted_time,
                 "%Y-%m-%d %H:%M:%S", local_time) == 0) {
        fputs("Could not format local time.\n", stderr);
        return 1;
    }

    puts(formatted_time);
    return 0;
}