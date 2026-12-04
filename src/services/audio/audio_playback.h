#ifndef AIWATCH_AUDIO_PLAYBACK_H
#define AIWATCH_AUDIO_PLAYBACK_H

#include <stddef.h>
#include <stdint.h>

/* 同步播放 16 位 PCM。sample_count 是所有声道的样本总数。
 * 多声道样本交错排列。播放完成返回 0，失败返回负数。
 */
int audio_playback_pcm16(const char *device, const int16_t *samples,
                         size_t sample_count, unsigned int sample_rate_hz,
                         unsigned int channels);

/* 同步播放 16 位 PCM WAV。播放完成返回 0，失败返回负数。 */
int audio_playback_wav(const char *device, const char *path);

#endif