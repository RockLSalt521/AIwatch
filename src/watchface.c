#define _POSIX_C_SOURCE 200809L
#include "lcd.h"

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <lvgl/lvgl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

enum { DRAW_ROWS = 32 };

_Alignas(4) static uint8_t draw_buffer[LCD_WIDTH * DRAW_ROWS * 2];
static volatile sig_atomic_t running = 1;

struct watchface {
    int lcd_fd;
    bool display_failed;
    bool backlight_on;
    bool wake_touch_active;
    lv_obj_t *date_label;
    lv_obj_t *time_label;
};

static void stop_watchface(int signum)
{
    (void)signum;
    running = 0;
}

static uint32_t monotonic_ms(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0;
    }

    return (uint32_t)((uint64_t)now.tv_sec * 1000u +
                      (uint64_t)now.tv_nsec / 1000000u);
}

static void flush_display(lv_display_t *display, const lv_area_t *area,
                          uint8_t *pixels)
{
    struct watchface *watch = lv_display_get_user_data(display);
    uint32_t stride = lv_draw_buf_width_to_stride(
        (uint32_t)lv_area_get_width(area), LV_COLOR_FORMAT_RGB565);

    if (!watch->display_failed &&
        lcd_write_rgb565(watch->lcd_fd, area->x1, area->y1,
                         area->x2, area->y2, pixels, stride) < 0) {
        perror("LCD write");
        watch->display_failed = true;
    }

    lv_display_flush_ready(display);
}

static void update_clock(lv_timer_t *timer)
{
    struct watchface *watch = lv_timer_get_user_data(timer);
    time_t now = time(NULL);
    struct tm local;
    char date_text[16];
    char time_text[16];

    if (now == (time_t)-1 || localtime_r(&now, &local) == NULL ||
        strftime(date_text, sizeof date_text, "%Y-%m-%d", &local) == 0 ||
        strftime(time_text, sizeof time_text, "%H:%M:%S", &local) == 0) {
        return;
    }

    if (strcmp(lv_label_get_text(watch->date_label), date_text) != 0) {
        lv_label_set_text(watch->date_label, date_text);
    }
    lv_label_set_text(watch->time_label, time_text);
}

static void read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    const int *touch_fd = lv_indev_get_user_data(input);
    lv_display_t *display = lv_indev_get_display(input);
    struct watchface *watch = lv_display_get_user_data(display);
    uint8_t reg = 0x02;
    uint8_t sample[5];

    struct i2c_msg messages[] = {
        { .addr = 0x15, .len = sizeof reg, .buf = &reg },
        { .addr = 0x15, .flags = I2C_M_RD,
          .len = sizeof sample, .buf = sample },
    };
    struct i2c_rdwr_ioctl_data transfer = {
        .msgs = messages,
        .nmsgs = 2,
    };

    data->state = LV_INDEV_STATE_RELEASED;
    if (ioctl(*touch_fd, I2C_RDWR, &transfer) != 2) {
        return;
    }

    if (sample[0] == 0) {
        watch->wake_touch_active = false;
        return;
    }
    if (sample[0] != 1) {
        return;
    }

    int x = ((sample[1] & 0x0f) << 8) | sample[2];
    int y = ((sample[3] & 0x0f) << 8) | sample[4];
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) {
        return;
    }

    if (!watch->backlight_on) {
        lcd_set_backlight(1);
        watch->backlight_on = true;
        watch->wake_touch_active = true;
    }

    if (watch->wake_touch_active) {
        lv_display_trigger_activity(display);
        return;
    }

    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PRESSED;
}
static void switch_screen(lv_event_t *event)
{
    lv_obj_t *destination = lv_event_get_user_data(event);
    lv_screen_load(destination);
}

static void add_navigation_button(lv_obj_t *parent, const char *text,
                                  lv_obj_t *destination)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_size(button, 128, 44);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -24);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, switch_screen, LV_EVENT_CLICKED, destination);
}


int main(void)
{
    struct watchface watch = { .lcd_fd = lcd_open() };
    if (watch.lcd_fd < 0) {
        perror("LCD initialization");
        return EXIT_FAILURE;
    }

    signal(SIGINT, stop_watchface);
    signal(SIGTERM, stop_watchface);

    lv_init();
    lv_tick_set_cb(monotonic_ms);

    lv_display_t *display = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    if (display == NULL) {
        fputs("Could not create LVGL display\n", stderr);
        lv_deinit();
        close(watch.lcd_fd);
        return EXIT_FAILURE;
    }

    lv_display_set_user_data(display, &watch);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw_buffer, NULL, sizeof draw_buffer,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_display);

    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x111822), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    watch.date_label = lv_label_create(screen);
    lv_label_set_text(watch.date_label, "---- -- --");
    lv_obj_set_style_text_font(watch.date_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(watch.date_label, lv_color_hex(0xAFC0CC), 0);
    lv_obj_align(watch.date_label, LV_ALIGN_CENTER, 0, -44);

    watch.time_label = lv_label_create(screen);
    lv_label_set_text(watch.time_label, "--:--:--");
    lv_obj_set_style_text_font(watch.time_label, &lv_font_montserrat_42, 0);
    lv_obj_set_style_text_color(watch.time_label, lv_color_hex(0xF3F4F6), 0);
    lv_obj_align(watch.time_label, LV_ALIGN_CENTER, 0, 15);

    lv_timer_t *timer = lv_timer_create(update_clock, 1000, &watch);
    if (timer == NULL) {
        fputs("Could not create clock timer\n", stderr);
        lv_deinit();
        close(watch.lcd_fd);
        return EXIT_FAILURE;
    }

    int touch_fd = open("/dev/i2c-2", O_RDWR | O_CLOEXEC);
    if (touch_fd < 0) {
        perror("Touch initialization");
    } else {
        lv_indev_t *input = lv_indev_create();
        if (input == NULL) {
            fputs("Could not create LVGL touch input\n", stderr);
            close(touch_fd);
            touch_fd = -1;
        } else {
            lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
            lv_indev_set_display(input, display);
            lv_indev_set_user_data(input, &touch_fd);
            lv_indev_set_read_cb(input, read_touch);
        }
    }

    if (touch_fd >= 0) {
        lv_obj_t *info_screen = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(info_screen, lv_color_hex(0x111822), 0);
        lv_obj_set_style_bg_opa(info_screen, LV_OPA_COVER, 0);

        lv_obj_t *info_label = lv_label_create(info_screen);
        lv_label_set_text(info_label, "AIWatch\nOrange Pi 3B\nTouch: I2C2");
        lv_obj_set_style_text_font(info_label, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(info_label, lv_color_hex(0xF3F4F6), 0);
        lv_obj_set_style_text_align(info_label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(info_label);

        add_navigation_button(screen, "Info", info_screen);
        add_navigation_button(info_screen, "Back", screen);
    }

    update_clock(timer);
    lv_refr_now(display);

    watch.backlight_on = !watch.display_failed;
    if (watch.backlight_on) {
        lcd_set_backlight(1);
        lv_display_trigger_activity(display);
    }

    const uint32_t backlight_idle_ms = 30000;
    const struct timespec pause = { .tv_nsec = 10000000L };
    while (running && !watch.display_failed) {
        lv_timer_handler();

        if (touch_fd >= 0 && watch.backlight_on &&
            lv_display_get_inactive_time(display) >= backlight_idle_ms) {
            lcd_set_backlight(0);
            watch.backlight_on = false;
        }

        nanosleep(&pause, NULL);
    }

    lcd_set_backlight(0);
    lv_deinit();
    if (touch_fd >= 0) {
        close(touch_fd);
    }
    close(watch.lcd_fd);
    return watch.display_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}