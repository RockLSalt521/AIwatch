#define _POSIX_C_SOURCE 200809L

#include "alarm_manager.h"
#include "voice_round.h"
#include "services/audio/audio_playback.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <time.h>

enum {
    SAMPLE_RATE = 16000,
    CHIME_SAMPLES = SAMPLE_RATE * 3 / 2,
    POLL_MS = 100,
    AUDIO_RETRY_MS = 1000,
};

/* 两个短音加一段静音。首尾渐变，循环边界保持安静，不依赖外部 WAV。 */
static void make_chime(int16_t *samples)
{
    const double tau = 6.283185307179586;
    const int length = SAMPLE_RATE / 4;
    for (int note = 0; note < 2; ++note) {
        int start = note * SAMPLE_RATE / 3;
        double hz = note == 0 ? 784.0 : 1046.5;
        for (int i = 0; i < length; ++i) {
            double envelope = sin(0.5 * tau * i / length);
            double wave = sin(tau * hz * i / SAMPLE_RATE);
            samples[start + i] = (int16_t)(10500.0 * envelope * wave);
        }
    }
}

static void *ring_worker(void *context)
{
    struct alarm_manager *manager = context;
    const struct audio_playback_control control = {
        .cancel = &manager->stop,
        .playing = &manager->playing,
        .repeat = true,
    };
    int16_t samples[CHIME_SAMPLES] = {0};
    make_chime(samples);

    /* 只在后台访问声卡。Voice 释放设备前短暂重试，拔出设备时降低重试频率。 */
    int last_error = 0;
    while (!atomic_load(&manager->stop)) {
        int status = audio_playback_pcm16_controlled(manager->device, samples,
                                                     CHIME_SAMPLES, SAMPLE_RATE, 1,
                                                     &control);
        if (atomic_load(&manager->stop)) {
            break;
        }
        if (status != last_error) {
            fprintf(stderr, "Alarm audio unavailable (%d), retrying\n", status);
            last_error = status;
        }
        int waits = status == -EBUSY ? 5 : 50;
        const struct timespec pause = { .tv_nsec = 20000000L };
        for (int i = 0; i < waits && !atomic_load(&manager->stop); ++i) {
            nanosleep(&pause, NULL);
        }
    }
    atomic_store(&manager->finished, true);
    return NULL;
}

static void start_worker(struct alarm_manager *manager)
{
    manager->last_start = lv_tick_get();
    atomic_store(&manager->stop, false);
    atomic_store(&manager->finished, false);
    int status = pthread_create(&manager->worker, NULL, ring_worker, manager);
    if (status == 0) {
        manager->worker_active = true;
    } else {
        fprintf(stderr, "Cannot start alarm audio: %d\n", status);
    }
}

lv_obj_t *alarm_manager_create(struct alarm_manager *manager, lv_display_t *display,
                               const char *device)
{
    manager->device = device;
    atomic_init(&manager->stop, false);
    atomic_init(&manager->playing, false);
    atomic_init(&manager->finished, false);
    alarm_service_set_time(&manager->alarm, 7, 30);
    return alarm_screen_create(&manager->view, &manager->alarm,
                               lv_display_get_layer_top(display));
}

bool alarm_manager_update(struct alarm_manager *manager, lv_display_t *display,
                          struct voice_round *voice)
{
    if (manager->view.screen == NULL) {
        return false;
    }

    /* STOP 后不在界面回调等待声卡退出，只回收已结束的线程。 */
    if (manager->worker_active && atomic_load(&manager->finished)) {
        alarm_manager_stop(manager);
    }

    struct alarm_service *alarm = &manager->alarm;
    bool visible = lv_display_get_screen_active(display) == manager->view.screen;
    if ((visible || alarm->state == ALARM_ARMED) &&
        lv_tick_elaps(manager->polled_at) >= POLL_MS) {
        manager->polled_at = lv_tick_get();
        time_t now = time(NULL);
        if (alarm_service_poll(alarm, now)) {
            manager->ringing_at = lv_tick_get();
            voice_round_interrupt(voice);
            alarm_screen_show_alert(&manager->view);
            if (!manager->worker_active) {
                start_worker(manager);
            }
        } else if (visible && alarm->state != ALARM_RINGING) {
            alarm_screen_update_day(&manager->view, now);
        }
    }

    if (alarm->state != ALARM_RINGING) {
        if (manager->worker_active) {
            atomic_store(&manager->stop, true);
        }
        return false;
    }

    if (!manager->worker_active && lv_tick_elaps(manager->last_start) >= AUDIO_RETRY_MS) {
        start_worker(manager);
    }
    bool unavailable = lv_tick_elaps(manager->ringing_at) >= AUDIO_RETRY_MS &&
                       !atomic_load(&manager->playing);
    alarm_screen_set_audio_missing(&manager->view, unavailable);
    return true;
}

void alarm_manager_stop(struct alarm_manager *manager)
{
    if (manager->worker_active) {
        atomic_store(&manager->stop, true);
        pthread_join(manager->worker, NULL);
        manager->worker_active = false;
    }
}
