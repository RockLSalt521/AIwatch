#define _POSIX_C_SOURCE 200809L

#include "audio_volume.h"

#include <alsa/asoundlib.h>
#include <errno.h>

static int open_speaker(const char *control_device, snd_mixer_t **mixer_out,
                        snd_mixer_elem_t **speaker_out)
{
    snd_mixer_t *mixer = NULL;
    int status = snd_mixer_open(&mixer, 0);
    if (status < 0) {
        return status;
    }

    status = snd_mixer_attach(mixer, control_device);
    if (status >= 0) {
        status = snd_mixer_selem_register(mixer, NULL, NULL);
    }
    if (status >= 0) {
        status = snd_mixer_load(mixer);
    }
    if (status < 0) {
        goto fail;
    }

    snd_mixer_selem_id_t *id = NULL;
    status = snd_mixer_selem_id_malloc(&id);
    if (status < 0) {
        goto fail;
    }

    snd_mixer_selem_id_set_name(id, "Speaker");
    snd_mixer_selem_id_set_index(id, 0);
    snd_mixer_elem_t *speaker = snd_mixer_find_selem(mixer, id);
    snd_mixer_selem_id_free(id);

    if (speaker == NULL || !snd_mixer_selem_has_playback_volume(speaker)) {
        status = -ENODEV;
        goto fail;
    }

    /* 此混音器句柄用百分比读写，ALSA 负责换算硬件档位。 */
    status = snd_mixer_selem_set_playback_volume_range(speaker, 0, 100);
    if (status < 0) {
        goto fail;
    }

    *mixer_out = mixer;
    *speaker_out = speaker;
    return 0;

fail:
    snd_mixer_close(mixer);
    return status;
}

int audio_volume_get_percent(const char *control_device, unsigned int *percent)
{
    if (control_device == NULL || percent == NULL) {
        return -EINVAL;
    }

    snd_mixer_t *mixer;
    snd_mixer_elem_t *speaker;
    int status = open_speaker(control_device, &mixer, &speaker);
    if (status < 0) {
        return status;
    }

    long value = 0;
    status = snd_mixer_selem_get_playback_volume(
        speaker, SND_MIXER_SCHN_FRONT_LEFT, &value);
    int close_status = snd_mixer_close(mixer);
    if (status < 0 || close_status < 0) {
        return status < 0 ? status : close_status;
    }

    *percent = (unsigned int)value;
    return 0;
}

int audio_volume_set_percent(const char *control_device, unsigned int percent)
{
    if (control_device == NULL || percent > 100) {
        return -EINVAL;
    }

    snd_mixer_t *mixer;
    snd_mixer_elem_t *speaker;
    int status = open_speaker(control_device, &mixer, &speaker);
    if (status < 0) {
        return status;
    }

    status = snd_mixer_selem_set_playback_volume_all(speaker, (long)percent);
    int close_status = snd_mixer_close(mixer);
    return status < 0 ? status : close_status;
}