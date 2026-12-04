#define _POSIX_C_SOURCE 200809L

#include "audio_capture.h"

#include <alsa/asoundlib.h>
#include <errno.h>
#include <fcntl.h>
#include <sndfile.h>
#include <stdint.h>
#include <unistd.h>

enum {
    CAPTURE_RATE_HZ = 16000,
    CAPTURE_CHANNELS = 1,
    CAPTURE_BLOCK_FRAMES = 320,
    CAPTURE_LATENCY_US = 100000,
};

static int capture_frames(snd_pcm_t *pcm, SNDFILE *wav,
                          uint64_t remaining_frames,
                          audio_capture_control_fn control, void *context)
{
    int16_t samples[CAPTURE_BLOCK_FRAMES * CAPTURE_CHANNELS];
    const uint64_t total_frames = remaining_frames;

    for (;;) {
        enum audio_capture_action action = control != NULL
            ? control(context) : AUDIO_CAPTURE_CONTINUE;

        /* 取消走失败清理，结束则保留已写入的录音。 */
        if (action == AUDIO_CAPTURE_CANCEL) {
            return -ECANCELED;
        }
        if (action == AUDIO_CAPTURE_FINISH) {
            return remaining_frames == total_frames ? -ENODATA : 0;
        }
        if (remaining_frames == 0) {
            break;
        }

        snd_pcm_uframes_t requested = CAPTURE_BLOCK_FRAMES;
        if (remaining_frames < requested) {
            requested = (snd_pcm_uframes_t)remaining_frames;
        }

        snd_pcm_sframes_t received = snd_pcm_readi(pcm, samples, requested);
        if (received < 0) {
            int status = snd_pcm_recover(pcm, (int)received, 1);
            if (status < 0) {
                return status;
            }
            received = snd_pcm_readi(pcm, samples, requested);
        }
        if (received <= 0) {
            return received == 0 ? -EIO : (int)received;
        }

        /* 按实际读到的帧数写入，短读时继续采集。 */
        if (sf_writef_short(wav, samples, received) != received) {
            return -EIO;
        }
        remaining_frames -= (uint64_t)received;
    }

    return 0;
}

int audio_capture_wav(const char *device, const char *path,
                      unsigned int duration_seconds)
{
    return audio_capture_wav_controlled(device, path, duration_seconds,
                                        NULL, NULL);
}

int audio_capture_wav_controlled(const char *device, const char *path,
                                 unsigned int max_duration_seconds,
                                 audio_capture_control_fn control,
                                 void *context)
{
    if (device == NULL || path == NULL || max_duration_seconds == 0) {
        return -EINVAL;
    }

    uint64_t frame_count = (uint64_t)max_duration_seconds * CAPTURE_RATE_HZ;
    if (frame_count > (UINT32_MAX - 36u) / sizeof(int16_t)) {
        return -EFBIG;
    }

    snd_pcm_t *pcm = NULL;
    int status = snd_pcm_open(&pcm, device, SND_PCM_STREAM_CAPTURE, 0);
    if (status < 0) {
        return status;
    }

    int output_fd = -1;
    SNDFILE *wav = NULL;

    status = snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16,
                                SND_PCM_ACCESS_RW_INTERLEAVED,
                                CAPTURE_CHANNELS, CAPTURE_RATE_HZ, 1,
                                CAPTURE_LATENCY_US);
    if (status < 0) {
        goto cleanup;
    }

    /* 只创建新文件，防止覆盖已有录音。 */
    output_fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (output_fd < 0) {
        status = -errno;
        goto cleanup;
    }

    SF_INFO info = {
        .samplerate = CAPTURE_RATE_HZ,
        .channels = CAPTURE_CHANNELS,
        .format = SF_FORMAT_WAV | SF_FORMAT_PCM_16,
    };
    wav = sf_open_fd(output_fd, SFM_WRITE, &info, SF_FALSE);
    if (wav == NULL) {
        status = -EIO;
        goto cleanup;
    }

    status = capture_frames(pcm, wav, frame_count, control, context);

cleanup:
    /* 关闭 WAV 时完成文件头，再释放描述符和声卡。 */
    if (wav != NULL && sf_close(wav) != 0 && status == 0) {
        status = -EIO;
    }
    if (output_fd >= 0 && close(output_fd) != 0 && status == 0) {
        status = -errno;
    }

    int close_status = snd_pcm_close(pcm);
    if (status == 0 && close_status < 0) {
        status = close_status;
    }
    if (status < 0 && output_fd >= 0) {
        unlink(path);
    }

    return status;
}