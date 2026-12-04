#ifndef AIWATCH_TTS_SERVICE_H
#define AIWATCH_TTS_SERVICE_H

/* 将 UTF-8 文本合成为 WAV。成功返回 0，失败返回负 errno。 */
int tts_synthesize_wav(const char *text, const char *wav_path);

#endif