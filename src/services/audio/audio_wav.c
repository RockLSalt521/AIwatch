#include "audio_playback.h"

#include <errno.h>
#include <sndfile.h>
#include <stdlib.h>

int audio_playback_wav(const char *device, const char *path)
{
    return audio_playback_wav_controlled(device, path, NULL);
}

int audio_playback_wav_controlled(const char *device, const char *path,
                                  const struct audio_playback_control *control)
{
    if (device == NULL || path == NULL) {
        return -EINVAL;
    }

    SF_INFO info = {0};
    SNDFILE *file = sf_open(path, SFM_READ, &info);
    if (file == NULL) {
        return -EIO;
    }

    int type = info.format & SF_FORMAT_TYPEMASK;
    int subtype = info.format & SF_FORMAT_SUBMASK;
    if ((type != SF_FORMAT_WAV && type != SF_FORMAT_WAVEX) ||
        subtype != SF_FORMAT_PCM_16) {
        sf_close(file);
        return -ENOTSUP;
    }

    /* WAV 提供帧数，每帧包含每个声道各一个样本。 */
    if (info.frames <= 0 || info.channels <= 0 || info.samplerate <= 0) {
        sf_close(file);
        return -EINVAL;
    }
    if ((uintmax_t)info.frames >
        SIZE_MAX / sizeof(int16_t) / (size_t)info.channels) {
        sf_close(file);
        return -EOVERFLOW;
    }

    size_t sample_count = (size_t)info.frames * (size_t)info.channels;
    int16_t *samples = malloc(sample_count * sizeof *samples);
    if (samples == NULL) {
        sf_close(file);
        return -ENOMEM;
    }

    sf_count_t frames_read = sf_readf_short(file, samples, info.frames);
    int close_status = sf_close(file);

    int status = -EIO;
    if (frames_read == info.frames && close_status == 0) {
        status = audio_playback_pcm16_controlled(device, samples, sample_count,
                                                 (unsigned int)info.samplerate,
                                                 (unsigned int)info.channels, control);
    }

    free(samples);
    return status;
}
