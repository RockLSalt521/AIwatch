#ifndef AIWATCH_AUDIO_VOLUME_H
#define AIWATCH_AUDIO_VOLUME_H

/* 读写 Speaker 播放音量，百分比范围为 0–100。 */
int audio_volume_get_percent(const char *control_device, unsigned int *percent);
int audio_volume_set_percent(const char *control_device, unsigned int percent);

#endif