#define _POSIX_C_SOURCE 200809L

#include "audio_playback.h"

#include <alsa/asoundlib.h>
#include <errno.h>

enum {
    PLAYBACK_CHUNK_FRAMES = 1024,
    PLAYBACK_LATENCY_US = 100000,
    PLAYBACK_WAIT_MS = 20,
    PLAYBACK_STALL_LIMIT = 50,
};

int audio_playback_pcm16(const char *device, const int16_t *samples,
                         size_t sample_count, unsigned int sample_rate_hz,
                         unsigned int channels)
{
    return audio_playback_pcm16_controlled(device, samples, sample_count,
                                          sample_rate_hz, channels, NULL);
}

static bool canceled(const struct audio_playback_control *control)
{
    return control != NULL && atomic_load(control->cancel);
}

int audio_playback_pcm16_controlled(const char *device, const int16_t *samples,
                                    size_t sample_count, unsigned int sample_rate_hz,
                                    unsigned int channels,
                                    const struct audio_playback_control *control)
{
    if (device == NULL || samples == NULL || sample_count == 0 ||
        sample_rate_hz == 0 || channels == 0 || sample_count % channels != 0 ||
        (control != NULL && control->cancel == NULL)) {
        return -EINVAL;
    }
    if (canceled(control)) {
        return -ECANCELED;
    }

    /* 受控播放不阻塞等待声卡，Voice 被抢占时尽快交出设备。 */
    snd_pcm_t *pcm = NULL;
    int flags = control != NULL ? SND_PCM_NONBLOCK : 0;
    int status = snd_pcm_open(&pcm, device, SND_PCM_STREAM_PLAYBACK, flags);
    if (status < 0) {
        return status;
    }
    status = snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16,
                                SND_PCM_ACCESS_RW_INTERLEAVED,
                                channels, sample_rate_hz, 1,
                                PLAYBACK_LATENCY_US);
    if (status < 0) {
        snd_pcm_close(pcm);
        return status;
    }

    /* 按实际写入帧数推进。循环播放复用同一个 PCM 句柄。 */
    const size_t frames = sample_count / channels;
    size_t offset = 0;
    unsigned int stalls = 0;
    while (!canceled(control)) {
        size_t count = frames - offset;
        if (count > PLAYBACK_CHUNK_FRAMES) {
            count = PLAYBACK_CHUNK_FRAMES;
        }
        snd_pcm_sframes_t n = snd_pcm_writei(pcm, samples + offset * channels, count);
        /* 声卡连续无进展时退出本轮，闹钟线程会重新打开设备。 */
        if (n <= 0 && ++stalls > PLAYBACK_STALL_LIMIT) {
            status = -ETIMEDOUT;
            break;
        }
        if (n == -EAGAIN || n == 0) {
            int ready = snd_pcm_wait(pcm, PLAYBACK_WAIT_MS);
            if (ready >= 0) {
                continue;
            }
            n = ready;
        }
        if (n < 0) {
            /* 挂起时交由上层重试，避免 recover 长时间等待恢复。 */
            status = n == -ESTRPIPE ? (int)n : snd_pcm_recover(pcm, (int)n, 1);
            if (status < 0) {
                break;
            }
            continue;
        }

        stalls = 0;
        if (control != NULL && control->playing != NULL) {
            atomic_store(control->playing, true);
        }
        offset += (size_t)n;
        if (offset == frames) {
            if (control == NULL || !control->repeat) {
                break;
            }
            offset = 0;
        }
    }

    if (canceled(control)) {
        status = -ECANCELED;
    }
    if (status == 0) {
        /* 仅正常播完的短尾音需要排空，取消时丢弃缓存。 */
        status = snd_pcm_nonblock(pcm, 0);
        if (status == 0) {
            status = snd_pcm_drain(pcm);
        }
    } else {
        snd_pcm_drop(pcm);
    }
    if (control != NULL && control->playing != NULL) {
        atomic_store(control->playing, false);
    }
    int close_status = snd_pcm_close(pcm);
    return status < 0 ? status : close_status;
}
