#define _POSIX_C_SOURCE 200809L

#include "aiwatch_version.h"
#include "alarm_manager.h"
#include "data_manager.h"
#include "display_port.h"
#include "display_profile.h"
#include "lvgl_loop.h"
#include "motion_monitor.h"
#include "screen_idle.h"
#include "system_monitor.h"
#include "touch_port.h"
#include "voice_round.h"
#include "lcd.h"
#include "heart_rate_round.h"
#include "health_readout.h"
#include "services/timer/timer_service.h"
#include "ui/components/focus_notice.h"
#include "ui/screens/apps_screen.h"
#include "ui/screens/clock_screen.h"
#include "ui/screens/face_screen.h"
#include "ui/screens/focus_screen.h"
#include "ui/screens/heart_rate_screen.h"
#include "ui/screens/info_screen.h"
#include "ui/screens/motion_screen.h"
#include "ui/screens/settings_screen.h"
#include "ui/screens/stats_screen.h"
#include "ui/screens/stopwatch_screen.h"
#include "ui/screens/timer_screen.h"
#include "ui/screens/voice_screen.h"
#include "ui/screens/watchface.h"

#include <lvgl/lvgl.h>
#include <errno.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "Exit flag must be lock-free");
static atomic_int running = 1;

/* 信号回调只通知主循环退出，资源由正常退出流程释放。 */
static void stop_app(int signum)
{
    (void)signum;
    running = 0;
}

static const char usb_audio_device[] = "plughw:CARD=Device,DEV=0";

#define VOICE_TEMP_TEMPLATE "/tmp/aiwatch-voice-XXXXXX"
#define VOICE_QUESTION_SUFFIX "/question.wav"
#define VOICE_REPLY_SUFFIX "/reply.wav"

struct voice_session {
    struct voice_round round;
    const struct alarm_service *alarm;
    struct voice_screen_view view;
    enum voice_round_state shown_state;
    const char *reply_path;
    char temp_dir[sizeof VOICE_TEMP_TEMPLATE];
    char question_path[sizeof VOICE_TEMP_TEMPLATE + sizeof VOICE_QUESTION_SUFFIX - 1];
    char generated_reply_path[sizeof VOICE_TEMP_TEMPLATE + sizeof VOICE_REPLY_SUFFIX - 1];
};

static int finish_voice_session(struct voice_session *voice)
{
    voice_round_request_cancel(&voice->round);
    int status = voice_round_join(&voice->round);

    /* 回收线程后，再清理本轮的录音和合成回复。 */
    if (!voice->round.thread_active && voice->temp_dir[0] != '\0') {
        unlink(voice->question_path);
        unlink(voice->generated_reply_path);
        rmdir(voice->temp_dir);
        voice->temp_dir[0] = '\0';
    }

    return status;
}

static void start_voice_session(lv_event_t *event)
{
    struct voice_session *voice = lv_event_get_user_data(event);
    if (voice->round.thread_active || voice->alarm->state == ALARM_RINGING) {
        return;
    }

    bool use_asr = voice_round_uses_asr(&voice->round);
    if (!use_asr && (voice->reply_path == NULL || voice->reply_path[0] == '\0')) {
        voice_screen_set_status(&voice->view, "Reply WAV missing", false);
        return;
    }

    snprintf(voice->temp_dir, sizeof voice->temp_dir, "%s", VOICE_TEMP_TEMPLATE);
    if (mkdtemp(voice->temp_dir) == NULL) {
        voice->temp_dir[0] = '\0';
        perror("Voice recording directory");
        voice_screen_set_status(&voice->view, "Cannot create recording", false);
        return;
    }

    snprintf(voice->question_path, sizeof voice->question_path, "%s%s",
             voice->temp_dir, VOICE_QUESTION_SUFFIX);
    snprintf(voice->generated_reply_path, sizeof voice->generated_reply_path, "%s%s",
             voice->temp_dir, VOICE_REPLY_SUFFIX);

    const char *reply_path = use_asr ? voice->generated_reply_path : voice->reply_path;
    int status = voice_round_start(&voice->round, usb_audio_device,
                                   voice->question_path, reply_path);
    if (status < 0) {
        finish_voice_session(voice);
        fprintf(stderr, "Voice start failed: %d\n", status);
        voice_screen_set_status(&voice->view, "Could not start", false);
        return;
    }

    voice->shown_state = VOICE_ROUND_RECORDING;
    voice_screen_show_recording(&voice->view);
}

static void finish_voice_recording(lv_event_t *event)
{
    struct voice_session *voice = lv_event_get_user_data(event);
    voice_round_request_finish(&voice->round);
}

static void cancel_voice_recording(lv_event_t *event)
{
    struct voice_session *voice = lv_event_get_user_data(event);
    voice_round_request_cancel(&voice->round);
}

static void update_voice_session(struct voice_session *voice)
{
    enum voice_round_state state = voice_round_get_state(&voice->round);
    if (state == voice->shown_state) {
        return;
    }
    voice->shown_state = state;

    if (state == VOICE_ROUND_FINISHING) {
        voice_screen_set_status(&voice->view, "Saving...", true);
    } else if (state == VOICE_ROUND_CANCELING) {
        voice_screen_set_status(&voice->view, "Canceling...", true);
    } else if (state == VOICE_ROUND_TRANSCRIBING) {
        voice_screen_set_status(&voice->view, "Transcribing...", true);
    } else if (state == VOICE_ROUND_PREPARING_REPLY ||
               state == VOICE_ROUND_PLAYING) {
        const char *message = state == VOICE_ROUND_PREPARING_REPLY
                                  ? "Preparing reply..."
                                  : "Playing reply...";
        voice_screen_set_status(&voice->view, message, true);
        /* 后台发布这两个状态时，本轮转写文本已经写完。 */
        voice_screen_set_transcript(&voice->view, voice->round.transcript);
    } else if (state == VOICE_ROUND_DONE || state == VOICE_ROUND_FAILED ||
               state == VOICE_ROUND_CANCELED ||
               state == VOICE_ROUND_TRANSCRIPTION_FAILED ||
               state == VOICE_ROUND_REPLY_FAILED) {
        int status = finish_voice_session(voice);
        if (status < 0 &&
            (state != VOICE_ROUND_CANCELED || voice->round.thread_active)) {
            fprintf(stderr, "Voice round failed: %d\n", status);
        }

        const char *message = status == 0 ? "Complete" : "Audio failed";
        if (!voice->round.thread_active) {
            voice_screen_set_transcript(&voice->view, voice->round.transcript);
            if (state == VOICE_ROUND_CANCELED) {
                message = "Ready";
            } else if (state == VOICE_ROUND_TRANSCRIPTION_FAILED) {
                message = status == -ENODATA ? "No speech detected"
                                            : "Transcription failed";
            } else if (state == VOICE_ROUND_REPLY_FAILED) {
                message = "Reply failed";
            }
        }
        voice_screen_set_status(&voice->view, message,
                                voice->round.thread_active);
    }
}


/* LVGL 和倒计时共用单调时钟，用于计算实际经过的时间。 */
static uint32_t monotonic_ms(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0;
    }

    return (uint32_t)((uint64_t)now.tv_sec * 1000u +
                      (uint64_t)now.tv_nsec / 1000000u);
}

static void reset_motion_steps(void *context)
{
    motion_monitor_reset_steps(context);
}

static int run_ui(int lcd_fd)
{
    /* 应用持有运行期间的状态，页面和设备回调只借用其地址。 */
    struct watchface_view watch = {0};
    struct info_screen_view info = {0};
    struct system_monitor monitor = {0};
    struct screen_idle idle = {0};
    struct timer_service countdown;
    timer_service_init(&countdown, 60U * 1000U);
    struct timer_screen_view timer_view = {
        .countdown = { .timer = &countdown },
    };
    struct stopwatch_screen_view stopwatch_view = {0};

    struct timer_service focus_timer;
    timer_service_init(&focus_timer, FOCUS_DEFAULT_DURATION_MS);
    struct focus_screen_view focus_view = {
        .countdown = { .timer = &focus_timer },
    };
    struct focus_notice completion_notice = {0};
    struct face_screen_view face_playback = {0};
    struct motion_monitor motion = {0};
    struct settings_view settings = {
        .idle = &idle,
        .volume_device = "hw:Device",
    };

    lv_init();
    lv_tick_set_cb(monotonic_ms);

    struct display_port display_state = {
        .lcd_fd = lcd_fd,
    };
    lv_display_t *display = display_port_create(&display_state);
    if (display == NULL) {
        fputs("Could not create LVGL display\n", stderr);
        lv_deinit();
        return EXIT_FAILURE;
    }

    /* 使用 LVGL 的默认活动屏幕作为表盘。 */
    lv_obj_t *screen = lv_screen_active();
    if (!watchface_create(screen, &watch)) {
        fputs("Could not create clock timer\n", stderr);
        lv_deinit();
        return EXIT_FAILURE;
    }

    /* 恢复配置后再启动触摸和运动线程，避免第一帧使用错误的安装方向。 */
    struct watch_preferences prefs = {
        .timeout_seconds = 30U, .volume_percent = -1,
        .wrist = { .enabled = true, .watch_normal = MOTION_AXIS_POS_Z },
    };
    struct data_manager *storage = data_manager_start(&prefs);
    idle.timeout_seconds = prefs.timeout_seconds;
    settings.wrist = prefs.wrist;
    settings.menu_layout = prefs.menu_layout;
    settings.volume_percent = prefs.volume_percent;
    settings.storage = storage;
    motion.storage = storage;
    watch.storage = storage;
    struct stats_screen_view stats = { .storage = storage };
    uint32_t audio_polled_at = lv_tick_get();

    struct alarm_manager alarm_manager = {0};
    struct clock_screen_view clock_view = {
        .alarm = &alarm_manager.alarm,
        .timer = &timer_view,
        .focus = &focus_timer,
        .stopwatch = &stopwatch_view.watch,
    };
    struct voice_session voice = {
        .alarm = &alarm_manager.alarm,
        .reply_path = getenv("AIWATCH_VOICE_REPLY_WAV"),
        .shown_state = VOICE_ROUND_IDLE,
    };
    voice_round_init(&voice.round, getenv("AIWATCH_ASR_MODEL_DIR"));

    struct heart_rate_round heart_rate;
    heart_rate_round_init(&heart_rate);
    heart_rate.storage = storage;
    struct heart_rate_screen_view health = { .storage = storage };
    struct health_readout reading = {0};
    uint32_t wrist_wakes = 0;
    struct motion_screen_view motion_view = { .storage = storage };
    struct motion_snapshot movement = {0};
    lv_obj_t *motion_screen = NULL;
    uint32_t motion_polled_at = 0;
    bool motion_available = false;
    bool was_motion_visible = false;

    /* 触摸可用时才创建 Apps 入口并启用自动熄屏。 */
    struct touch_port touch;
    bool touch_available = touch_port_start(&touch, display, &idle);
    if (touch_available) {
        const int motion_status = motion_monitor_start(&motion, settings.wrist);
        if (motion_status == 0) {
            settings.motion = &motion;
        } else {
            fprintf(stderr, "Motion worker start failed: %d\n", motion_status);
        }

        lv_obj_t *info_screen = info_screen_create(&info);
        lv_obj_t *settings_screen = settings_screen_create(&settings);
        lv_obj_t *timer_screen = timer_screen_create(&timer_view);
        lv_obj_t *focus_screen = focus_screen_create(&focus_view);
        lv_obj_t *voice_screen =
            voice_screen_create(&voice.view, start_voice_session,
                                finish_voice_recording, cancel_voice_recording,
                                &voice);
        heart_rate_screen_create(&health);
        motion_screen = motion_screen_create(&motion_view, reset_motion_steps, &motion);
        lv_obj_t *stats_screen = stats_screen_create(&stats, lv_display_get_layer_top(display));
        /* 闹钟提示层最后创建，响铃时覆盖其他提醒。 */
        focus_notice_create(&completion_notice, lv_display_get_layer_top(display));
        lv_obj_t *alarm_screen = alarm_manager_create(&alarm_manager, display, usb_audio_device);
        lv_obj_t *stopwatch_screen = stopwatch_screen_create(&stopwatch_view);
        lv_obj_t *clock_screen = clock_screen_create(&clock_view, alarm_screen, timer_screen,
                                                     focus_screen, stopwatch_screen);
        struct apps_config menu = {
            .initial_layout = settings.menu_layout,
            .on_layout = settings_screen_set_layout,
            .context = &settings,
        };
#ifdef AIWATCH_MENU_PREVIEW
        const char *samples = getenv("AIWATCH_MENU_PREVIEW_COUNT");
        if (samples && strcmp(samples, "15") == 0) menu.preview_count = 15;
        if (samples && strcmp(samples, "30") == 0) menu.preview_count = 30;
#endif
        lv_obj_t *apps = apps_screen_connect(screen, info_screen, settings_screen,
            clock_screen, voice_screen, health.screen, motion_screen, stats_screen, &menu);
        if (!apps) {
            fputs("Could not create Apps menu\n", stderr);
            display_state.failed = true;
        }
        health.menu = apps;
        motion_view.menu = apps;
        touch.apps = apps;
        touch.stats = stats.screen;
#ifdef AIWATCH_PROFILE
        if (apps) profile_attach(screen, apps, stats.pager);
#endif

        face_screen_connect(screen, &face_playback);
    }

    /* 主动更新日期和时间，首帧写入成功后再点亮背光。 */
    watchface_refresh(&watch);
    lv_refr_now(display);
    if (!display_state.failed) {
        screen_idle_start(&idle, display);
    }

    /* 每轮先更新倒计时，再处理 LVGL 任务和熄屏检查。 */
    while (running && !display_state.failed) {
        timer_screen_update(&timer_view);
        focus_screen_update(&focus_view);

        const bool alarm_ringing = alarm_manager_update(&alarm_manager, display, &voice.round);
        /* 同时到点时保留专注完成事件，停止闹钟后再显示。 */
        if (!alarm_ringing && timer_service_take_completion(&focus_timer)) {
            /* 自动唤醒屏幕，并从这次提示重新计算空闲时间。 */
            screen_idle_request_wake(&idle, display);
            focus_notice_show(&completion_notice);
        }
        focus_notice_update(&completion_notice);

        bool face_playing = face_screen_update(&face_playback, display);

        if (touch_available && lv_tick_elaps(audio_polled_at) >= 2000u) {
            audio_polled_at = lv_tick_get();
            settings_screen_poll_audio(&settings);
        }

        bool woke_by_wrist = false;
        const bool on_motion = motion_screen != NULL &&
            lv_display_get_screen_active(display) == motion_screen;
        bool motion_visible = on_motion && screen_idle_visible(&idle);
        if ((motion_visible && !was_motion_visible) ||
            (motion_screen != NULL && lv_tick_elaps(motion_polled_at) >= 100u)) {
            motion_polled_at = lv_tick_get();
            motion_available = motion_monitor_read(&motion, &movement);
            if (motion.wrist_debug && movement.wrist_raise) {
                fprintf(stderr, "[WRIST] event=%s sample=%s\n",
                        screen_idle_visible(&idle) ? "ALREADY_VISIBLE" : "REQUEST_WAKE",
                        motion_available ? "OK" : "INVALID");
            }
            if (movement.wrist_raise && !screen_idle_visible(&idle)) {
                woke_by_wrist = true;
                screen_idle_request_wake(&idle, display);
                motion_visible = on_motion;
                /* 只统计由抬腕触发的熄屏到亮屏，不含触摸和闹钟。 */
                if (wrist_wakes < UINT32_MAX) {
                    ++wrist_wakes;
                }
            }
            if (motion_visible) {
                motion_screen_update(&motion_view, motion_available ? &movement : NULL,
                                     wrist_wakes);
            }
        }
        was_motion_visible = motion_visible;

        /* 在测量页熄屏仍允许接触唤醒。历史页和其他应用不启动采样。 */
        const bool on_health = health.screen && lv_display_get_screen_active(display) == health.screen;
        const bool measuring = on_health && !health.in_history;
        const enum heart_rate_round_state heart_state = heart_rate_round_update(&heart_rate, measuring);
        if (measuring || reading.state != HEART_RATE_ROUND_IDLE) {
            health_readout_update(&reading, &heart_rate, heart_state, lv_tick_get());
        }
        const bool keep_health = reading.contact || reading.holding;
        screen_idle_set_keep_awake(&idle, display, alarm_ringing || face_playing || keep_health);
        if (on_health) {
            const bool moving = motion_available && movement.ready && movement.health_motion;
            heart_rate_screen_update(&health, &reading, moving, screen_idle_visible(&idle));
        }

        /* 计时和绘制分开，熄屏或响铃覆盖期间不重绘秒表和时钟首页。 */
        lv_obj_t *active = lv_display_get_screen_active(display);
        bool show_clock = touch_available && screen_idle_visible(&idle) && !alarm_ringing;
        const bool show_watch = screen_idle_visible(&idle) && active == screen;
        /* 只对本轮由抬腕唤醒的表盘播放一次，不把触摸、提醒或普通返回当作抬腕。 */
        if (woke_by_wrist && show_watch && !alarm_ringing && !completion_notice.visible &&
            !face_playing) {
            watchface_wrist_wake(&watch);
        }
        watchface_set_visible(&watch, show_watch);
        clock_screen_update(&clock_view, show_clock && active == clock_view.screen);
        stopwatch_screen_update(&stopwatch_view, show_clock && active == stopwatch_view.screen);

        stats_screen_update(&stats, show_clock && active == stats.screen,
                            show_clock && !completion_notice.visible && !face_playing &&
                            !keep_health);

        /* 只复用已有采样状态，不能再次读取并消费抬腕事件。 */
        const bool show_system = show_clock && active == info.screen &&
            info.show_system && !completion_notice.visible;
        struct system_metrics metrics;
        if (system_monitor_poll(&monitor, show_system, show_system ? lv_tick_get() : 0,
                                &metrics)) {
            const char *mpu = "Stopped";
            if (motion.started) {
                mpu = atomic_load(&motion.io_error) ? "I/O error" :
                      motion_available ? "Sampling" : "No data";
            }
            /* 隐藏 Health 时返回值总为 IDLE，保留线程上次的真实错误。 */
            const int state = atomic_load(&heart_rate.state);
            const char *max = state == HEART_RATE_ROUND_ERROR ? "Last error" :
                              state == HEART_RATE_ROUND_IDLE ? "Idle" : "Stopping";
            info_screen_update(&info, &metrics, mpu, max);
        }

        update_voice_session(&voice);
        const bool waking = idle.wake_pending;
        screen_idle_finish_wake(&idle, display);
        if (motion.wrist_debug && waking) {
            fprintf(stderr, "[WRIST] screen=%s\n", idle.backlight_on ? "ON" : "REFRESH_FAILED");
        }
        if (display_state.failed) break;
        const bool was_lit = idle.backlight_on;
        lvgl_loop_step(display, &idle, touch_available, active == screen);
        if (was_lit && !idle.backlight_on && motion_screen != NULL &&
            lv_display_get_screen_active(display) == motion_screen) {
            motion_screen_suspend(&motion_view);
            was_motion_visible = false;
        }
        if (motion.wrist_debug && was_lit && !idle.backlight_on) {
            fprintf(stderr, "[WRIST] screen=OFF\n");
        }
    }
    system_monitor_stop(&monitor);
    alarm_manager_stop(&alarm_manager);
    voice_round_interrupt(&voice.round);
    motion_monitor_stop(&motion);
    heart_rate_round_deinit(&heart_rate);
    /* 两个采样线程退出后，统一提交队列中剩余的设置、步数和测量。 */
    data_manager_stop(storage);

    /* 先回收音频线程，再释放应用和界面资源。 */
    finish_voice_session(&voice);
    voice_round_deinit(&voice.round);

    /* LVGL 释放输入设备后，再关闭它使用的 I²C 描述符。 */
    screen_idle_stop(&idle);
    lv_deinit();
    touch_port_stop(&touch);
    return display_state.failed ? EXIT_FAILURE : EXIT_SUCCESS;
}


int main(int argc, char *argv[])
{
    /* 查询版本时直接退出，避免与正在运行的服务抢占硬件。 */
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        puts("AIWatch Git: " AIWATCH_GIT_VERSION
             "  Build: " AIWATCH_BUILD_DATE " " AIWATCH_BUILD_TIME);
        return EXIT_SUCCESS;
    }
    if (argc != 1) {
        fprintf(stderr, "Usage: %s [--version]\n", argv[0]);
        return EXIT_FAILURE;
    }

    int lcd_fd = lcd_open();
    if (lcd_fd < 0) {
        perror("LCD initialization");
        return EXIT_FAILURE;
    }

    signal(SIGINT, stop_app);
    signal(SIGTERM, stop_app);

    /* 界面释放 LVGL 和触摸资源后，应用入口再关闭 LCD。 */
    int result = run_ui(lcd_fd);
#ifdef AIWATCH_PROFILE
    profile_finish();
#endif
    close(lcd_fd);
    return result;
}
