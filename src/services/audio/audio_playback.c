#define _POSIX_C_SOURCE 200809L

#include "audio_playback.h"

#include <alsa/asoundlib.h>
#include <errno.h>

enum {
    PLAYBACK_CHUNK_FRAMES = 1024,
    PLAYBACK_LATENCY_US = 100000,
};

int audio_playback_pcm16(const char *device, const int16_t *samples,
                         size_t sample_count, unsigned int sample_rate_hz,
                         unsigned int channels)
{
    if (device == NULL || samples == NULL || sample_count == 0 ||
        sample_rate_hz == 0 || channels == 0 ||
        sample_count % channels != 0) {
        return -EINVAL;
    }

    snd_pcm_t *pcm = NULL;
    int status = snd_pcm_open(&pcm, device, SND_PCM_STREAM_PLAYBACK, 0);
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

    /* ALSA 按帧计数，每帧包含所有声道的样本。 */
    size_t remaining_frames = sample_count / channels;
    while (remaining_frames > 0) {
        snd_pcm_uframes_t frames = PLAYBACK_CHUNK_FRAMES;
        if (remaining_frames < frames) {
            frames = (snd_pcm_uframes_t)remaining_frames;
        }

        snd_pcm_sframes_t written = snd_pcm_writei(pcm, samples, frames);
        if (written < 0) {
            status = snd_pcm_recover(pcm, (int)written, 1);
            if (status < 0) {
                break;
            }
            written = snd_pcm_writei(pcm, samples, frames);
        }

        if (written <= 0) {
            status = written == 0 ? -EIO : (int)written;
            break;
        }

        /* 短写时，只推进实际写入的帧。 */
        samples += (size_t)written * channels;
        remaining_frames -= (size_t)written;
    }

    if (status == 0) {
        status = snd_pcm_drain(pcm);
    }

    int close_status = snd_pcm_close(pcm);
    return status < 0 ? status : close_status;
}