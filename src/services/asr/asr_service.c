#include "asr_service.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include <json-c/json.h>
#include <sndfile.h>
#include <vosk_api.h>

enum {
    ASR_SAMPLE_RATE = 16000,
    ASR_BLOCK_SAMPLES = 4000,
};

struct asr_model {
    VoskModel *vosk;
};

struct transcript {
    char *text;
    size_t used;
    size_t capacity;
};

int asr_model_open(const char *model_path, struct asr_model **model)
{
    if (model == NULL) {
        return -EINVAL;
    }
    *model = NULL;

    if (model_path == NULL || model_path[0] == '\0') {
        return -EINVAL;
    }

    struct asr_model *opened = malloc(sizeof *opened);
    if (opened == NULL) {
        return -ENOMEM;
    }

    opened->vosk = vosk_model_new(model_path);
    if (opened->vosk == NULL) {
        free(opened);
        return -EIO;
    }

    *model = opened;
    return 0;
}

void asr_model_close(struct asr_model *model)
{
    if (model != NULL) {
        vosk_model_free(model->vosk);
        free(model);
    }
}

static int append_text(struct transcript *transcript, const char *text)
{
    size_t length = strlen(text);
    if (length == 0) {
        return 0;
    }

    size_t separator = transcript->used != 0 ? 1U : 0U;
    size_t available = transcript->capacity - transcript->used - separator;
    if (length >= available) {
        return -ENOSPC;
    }

    if (separator != 0) {
        transcript->text[transcript->used++] = ' ';
    }

    memcpy(transcript->text + transcript->used, text, length + 1);
    transcript->used += length;
    return 0;
}

static int append_result(struct transcript *transcript, const char *result)
{
    struct json_object *document =
        result == NULL ? NULL : json_tokener_parse(result);
    if (document == NULL) {
        return -EBADMSG;
    }

    struct json_object *text;
    int status = -EBADMSG;
    if (json_object_object_get_ex(document, "text", &text) &&
        json_object_is_type(text, json_type_string)) {
        status = append_text(transcript, json_object_get_string(text));
    }

    json_object_put(document);
    return status;
}

static int decode_wav(SNDFILE *wav, VoskRecognizer *recognizer,
                      struct transcript *transcript)
{
    short samples[ASR_BLOCK_SAMPLES];
    sf_count_t count;

    while ((count = sf_read_short(wav, samples, ASR_BLOCK_SAMPLES)) > 0) {
        int result = vosk_recognizer_accept_waveform_s(
            recognizer, samples, (int)count);
        if (result < 0) {
            return -EIO;
        }

        /* 保留录音中途已识别完成的句子。 */
        if (result == 1) {
            int status = append_result(transcript,
                                       vosk_recognizer_result(recognizer));
            if (status < 0) {
                return status;
            }
        }
    }

    if (sf_error(wav) != SF_ERR_NO_ERROR) {
        return -EIO;
    }

    /* 文件读完后再取一次结果，收集最后一段话。 */
    return append_result(transcript, vosk_recognizer_final_result(recognizer));
}

int asr_transcribe_wav(const struct asr_model *model, const char *wav_path,
                       char *text, size_t capacity)
{
    if (text == NULL || capacity == 0) {
        return -EINVAL;
    }
    text[0] = '\0';

    if (model == NULL || wav_path == NULL) {
        return -EINVAL;
    }

    SF_INFO info = {0};
    SNDFILE *wav = sf_open(wav_path, SFM_READ, &info);
    if (wav == NULL) {
        return -EIO;
    }

    int status = -EINVAL;
    int format = info.format & SF_FORMAT_TYPEMASK;
    if ((format != SF_FORMAT_WAV && format != SF_FORMAT_WAVEX) ||
        info.samplerate != ASR_SAMPLE_RATE || info.channels != 1 ||
        (info.format & SF_FORMAT_SUBMASK) != SF_FORMAT_PCM_16) {
        goto close_wav;
    }

    /* 每段录音新建识别器，复用已加载的模型。 */
    VoskRecognizer *recognizer =
        vosk_recognizer_new(model->vosk, (float)ASR_SAMPLE_RATE);
    if (recognizer == NULL) {
        status = -EIO;
        goto close_wav;
    }

    struct transcript transcript = {
        .text = text,
        .capacity = capacity,
    };
    status = decode_wav(wav, recognizer, &transcript);
    if (status == 0 && transcript.used == 0) {
        status = -ENODATA;
    }
    vosk_recognizer_free(recognizer);

close_wav:
    sf_close(wav);
    if (status < 0) {
        text[0] = '\0';
    }
    return status;
}