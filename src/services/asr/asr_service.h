#ifndef AIWATCH_ASR_SERVICE_H
#define AIWATCH_ASR_SERVICE_H

#include <stddef.h>

struct asr_model;

/* 一个模型可以转写多段录音，所有转写结束后再释放模型。 */
int asr_model_open(const char *model_path, struct asr_model **model);
void asr_model_close(struct asr_model *model);

/* text 由调用方提供，capacity 按字节计。失败时返回负 errno。 */
int asr_transcribe_wav(const struct asr_model *model, const char *wav_path,
                       char *text, size_t capacity);

#endif