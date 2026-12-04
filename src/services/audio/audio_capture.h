#ifndef AIWATCH_AUDIO_CAPTURE_H
#define AIWATCH_AUDIO_CAPTURE_H

/* 同步录制 16 kHz 单声道 PCM16 WAV，path 须是新文件路径。
 * 成功返回 0，失败返回负数。
 */
int audio_capture_wav(const char *device, const char *path,
                      unsigned int duration_seconds);

enum audio_capture_action {
    AUDIO_CAPTURE_CONTINUE,
    AUDIO_CAPTURE_FINISH,
    AUDIO_CAPTURE_CANCEL,
};

typedef enum audio_capture_action (*audio_capture_control_fn)(void *context);

/* 每块采样之间查询操作，回调应立即返回。达到最长时长时自动保存。 */
int audio_capture_wav_controlled(const char *device, const char *path,
                                 unsigned int max_duration_seconds,
                                 audio_capture_control_fn control,
                                 void *context);

#endif