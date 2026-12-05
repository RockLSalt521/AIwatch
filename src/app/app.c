#define _POSIX_C_SOURCE 200809L

#include "display_port.h"
#include "lvgl_loop.h"
#include "screen_idle.h"
#include "touch_port.h"
#include "voice_round.h"
#include "lcd.h"
#include "heart_rate_round.h"
#include "services/timer/timer_service.h"
#include "ui/components/countdown_view.h"
#include "ui/components/focus_notice.h"
#include "ui/screens/apps_screen.h"
#include "ui/screens/face_screen.h"
#include "ui/screens/focus_screen.h"
#include "ui/screens/heart_rate_screen.h"
#include "ui/screens/info_screen.h"
#include "ui/screens/settings_screen.h"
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

#define VOICE_TEMP_TEMPLATE "/tmp/aiwatch-voice-XXXXXX"
#define VOICE_QUESTION_SUFFIX "/question.wav"
#define VOICE_REPLY_SUFFIX "/reply.wav"

struct voice_session {
    struct voice_round round;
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
    if (voice->round.thread_active) {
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
    int status = voice_round_start(&voice->round, "plughw:CARD=Device,DEV=0",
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

static int run_ui(int lcd_fd)
{
    /* 应用持有运行期间的状态，页面和设备回调只借用其地址。 */
    struct watchface_view watch = {0};
    struct screen_idle idle = {
        .timeout_seconds = 30U,
    };
    struct timer_service countdown;
    timer_service_init(&countdown, 60U * 1000U);
    struct countdown_view timer_view = {
        .timer = &countdown,
    };

    struct timer_service focus_timer;
    timer_service_init(&focus_timer, FOCUS_DEFAULT_DURATION_MS);
    struct focus_screen_view focus_view = {
        .countdown = { .timer = &focus_timer },
    };
    struct focus_notice completion_notice = {0};
    struct face_screen_view face_playback = {0};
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

    struct voice_session voice = {
        .reply_path = getenv("AIWATCH_VOICE_REPLY_WAV"),
        .shown_state = VOICE_ROUND_IDLE,
    };
    voice_round_init(&voice.round, getenv("AIWATCH_ASR_MODEL_DIR"));

    struct heart_rate_round heart_rate;
    heart_rate_round_init(&heart_rate);
    lv_obj_t *heart_rate_screen = NULL;
    lv_obj_t *heart_rate_status_label = NULL;
    enum heart_rate_round_state shown_heart_rate_state = HEART_RATE_ROUND_IDLE;

    static const char *const heart_rate_text[] = {
        [HEART_RATE_ROUND_IDLE] = "No measurement",
        [HEART_RATE_ROUND_STARTING] = "Starting sensor",
        [HEART_RATE_ROUND_NO_CONTACT] = "Place finger",
        [HEART_RATE_ROUND_MEASURING] = "Measuring...",
        [HEART_RATE_ROUND_UNSTABLE] = "Signal unstable",
        [HEART_RATE_ROUND_ERROR] = "Sensor error",
    };


    /* 触摸可用时才创建 Apps 入口并启用自动熄屏。 */
    struct touch_port touch;
    bool touch_available = touch_port_start(&touch, display, &idle);
    if (touch_available) {
        lv_obj_t *info_screen = info_screen_create();
        lv_obj_t *settings_screen = settings_screen_create(&settings);
        lv_obj_t *timer_screen = timer_screen_create(&timer_view);
        lv_obj_t *focus_screen = focus_screen_create(&focus_view);
        lv_obj_t *voice_screen =
            voice_screen_create(&voice.view, start_voice_session,
                                finish_voice_recording, cancel_voice_recording,
                                &voice);
        heart_rate_screen = heart_rate_screen_create(&heart_rate_status_label);
        apps_screen_connect(screen, info_screen, settings_screen, timer_screen,
                            focus_screen, voice_screen, heart_rate_screen);

        face_screen_connect(screen, &face_playback);
        focus_notice_create(&completion_notice, lv_display_get_layer_top(display));
    }

    /* 主动更新日期和时间，首帧写入成功后再点亮背光。 */
    watchface_refresh(&watch);
    lv_refr_now(display);

    if (!display_state.failed) {
        screen_idle_start(&idle, display);
    }

    /* 每轮先更新倒计时，再处理 LVGL 任务和熄屏检查。 */
    while (running && !display_state.failed) {
        countdown_view_update(&timer_view);
        focus_screen_update(&focus_view);

        if (timer_service_take_completion(&focus_timer)) {
            /* 自动唤醒屏幕，并从这次提示重新计算空闲时间。 */
            screen_idle_start(&idle, display);
            focus_notice_show(&completion_notice);
        }
        focus_notice_update(&completion_notice);

        bool face_playing = face_screen_update(&face_playback, display);
        const bool heart_rate_visible = heart_rate_screen != NULL &&
            lv_display_get_screen_active(display) == heart_rate_screen;
        const enum heart_rate_round_state heart_rate_state =
            heart_rate_round_update(&heart_rate, heart_rate_visible);

        /* 测量期间保持亮屏，出结果后恢复原来的熄屏规则。 */
        screen_idle_set_keep_awake(&idle, display,
            face_playing || heart_rate_state == HEART_RATE_ROUND_MEASURING);

        if (heart_rate_status_label != NULL &&
            heart_rate_state != shown_heart_rate_state) {
            if (heart_rate_state == HEART_RATE_ROUND_VALID) {
                const unsigned int bpm = atomic_load(&heart_rate.bpm);
                lv_label_set_text_fmt(heart_rate_status_label, "%u BPM", bpm);
            } else {
                lv_label_set_text(heart_rate_status_label,
                                  heart_rate_text[heart_rate_state]);
            }
            shown_heart_rate_state = heart_rate_state;
        }

        update_voice_session(&voice);
        lvgl_loop_step(display, &idle, touch_available);
    }
    heart_rate_round_deinit(&heart_rate);

    /* 先回收音频线程，再释放应用和界面资源。 */
    finish_voice_session(&voice);
    voice_round_deinit(&voice.round);

    /* LVGL 释放输入设备后，再关闭它使用的 I²C 描述符。 */
    screen_idle_stop(&idle);
    lv_deinit();
    touch_port_stop(&touch);
    return display_state.failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

int main(void)
{
    int lcd_fd = lcd_open();
    if (lcd_fd < 0) {
        perror("LCD initialization");
        return EXIT_FAILURE;
    }

    signal(SIGINT, stop_app);
    signal(SIGTERM, stop_app);

    /* 界面释放 LVGL 和触摸资源后，应用入口再关闭 LCD。 */
    int result = run_ui(lcd_fd);
    close(lcd_fd);
    return result;
}