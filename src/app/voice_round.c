#define _POSIX_C_SOURCE 200809L

#include "voice_round.h"
#include "services/audio/audio_capture.h"
#include "services/audio/audio_playback.h"
#include "services/qa/qa_service.h"
#include "services/tts/tts_service.h"
#ifdef AIWATCH_HAVE_VOSK
#include "services/asr/asr_service.h"
#endif

#include <errno.h>
#include <stddef.h>
#include <stdio.h>

enum { VOICE_MAX_RECORD_SECONDS = 60 };

static enum audio_capture_action recording_action(void *context)
{
    const struct voice_round *round = context;
    enum voice_round_state state = voice_round_get_state(round);

    if (atomic_load(&round->interrupted)) {
        return AUDIO_CAPTURE_CANCEL;
    }
    if (state == VOICE_ROUND_FINISHING) {
        return AUDIO_CAPTURE_FINISH;
    }
    if (state == VOICE_ROUND_CANCELING) {
        return AUDIO_CAPTURE_CANCEL;
    }
    return AUDIO_CAPTURE_CONTINUE;
}

static bool begin_processing(struct voice_round *round,
                             enum voice_round_state next_state)
{
    int state = atomic_load(&round->state);

    /* 取消和录音后处理共用一次状态切换，先成功的一方生效。 */
    while (state == VOICE_ROUND_RECORDING || state == VOICE_ROUND_FINISHING) {
        if (atomic_compare_exchange_weak(&round->state, &state, next_state)) {
            return true;
        }
    }
    return false;
}

static int transcribe_question(struct voice_round *round)
{
#ifdef AIWATCH_HAVE_VOSK
    /* 第一次在后台加载模型，后续录音复用同一个模型。 */
    if (round->asr_model == NULL) {
        int status = asr_model_open(round->asr_model_path, &round->asr_model);
        if (status < 0) {
            fprintf(stderr, "Could not load Voice model: %s (%d)\n",
                    round->asr_model_path, status);
            return status;
        }
    }

    int status = asr_transcribe_wav(round->asr_model, round->question_path,
                                    round->transcript, sizeof round->transcript);
    if (status == 0) {
        fprintf(stderr, "Voice transcript: %s\n", round->transcript);
    }
    return status;
#else
    (void)round;
    return -ENOTSUP;
#endif
}

bool voice_round_uses_asr(const struct voice_round *round)
{
    return round->asr_model_path != NULL && round->asr_model_path[0] != '\0';
}

static int prepare_reply(struct voice_round *round)
{
    char answer[128];
    int status = qa_service_answer(round->transcript, answer, sizeof answer);
    if (status < 0) {
        return status;
    }

    /* 超出本地问答范围时，问答服务也会返回一句可播报的提示。 */
    fprintf(stderr, "Voice answer: %s\n", answer);
    return tts_synthesize_wav(answer, round->reply_path);
}

static void *run_voice_round(void *context)
{
    struct voice_round *round = context;

    int status = -ECANCELED;
    if (!atomic_load(&round->interrupted)) {
        status = audio_capture_wav_controlled(
            round->device, round->question_path, VOICE_MAX_RECORD_SECONDS,
            recording_action, round);
    }

    enum voice_round_state final_state = VOICE_ROUND_FAILED;
    bool use_asr = voice_round_uses_asr(round);
    enum voice_round_state next_state =
        use_asr ? VOICE_ROUND_TRANSCRIBING : VOICE_ROUND_PLAYING;

    if (status == 0 && !begin_processing(round, next_state)) {
        status = -ECANCELED;
    }

    if (status == 0 && use_asr && !atomic_load(&round->interrupted)) {
        status = transcribe_question(round);
        if (status < 0) {
            final_state = VOICE_ROUND_TRANSCRIPTION_FAILED;
        }
    }

    if (status == 0 && use_asr && !atomic_load(&round->interrupted)) {
        /* 发布转写结果供界面读取，同时在后台生成回复。 */
        atomic_store(&round->state, VOICE_ROUND_PREPARING_REPLY);
        status = prepare_reply(round);
        if (status < 0) {
            final_state = VOICE_ROUND_REPLY_FAILED;
        } else {
            atomic_store(&round->state, VOICE_ROUND_PLAYING);
        }
    }

    /* 转写或合成已经在执行时，允许该步骤返回，但不再播放旧回复。 */
    if (status == 0 && !atomic_load(&round->interrupted)) {
        const struct audio_playback_control control = { .cancel = &round->interrupted };
        status = audio_playback_wav_controlled(round->device, round->reply_path, &control);
    }
    if (atomic_load(&round->interrupted)) {
        status = -ECANCELED;
    }

    if (status == 0) {
        final_state = VOICE_ROUND_DONE;
    } else if (status == -ECANCELED) {
        final_state = VOICE_ROUND_CANCELED;
    }

    round->result = status;
    atomic_store(&round->state, final_state);
    return NULL;
}

bool voice_round_request_finish(struct voice_round *round)
{
    int expected = VOICE_ROUND_RECORDING;
    return atomic_compare_exchange_strong(&round->state, &expected,
                                          VOICE_ROUND_FINISHING);
}

bool voice_round_request_cancel(struct voice_round *round)
{
    int expected = VOICE_ROUND_RECORDING;
    return atomic_compare_exchange_strong(&round->state, &expected,
                                          VOICE_ROUND_CANCELING);
}

void voice_round_interrupt(struct voice_round *round)
{
    if (round->thread_active) {
        atomic_store(&round->interrupted, true);
        voice_round_request_cancel(round);
    }
}

void voice_round_init(struct voice_round *round, const char *asr_model_path)
{
    atomic_init(&round->state, VOICE_ROUND_IDLE);
    atomic_init(&round->interrupted, false);
    round->thread_active = false;
    round->asr_model_path = asr_model_path;
    round->asr_model = NULL;
    round->transcript[0] = '\0';
    round->result = 0;
}

void voice_round_deinit(struct voice_round *round)
{
    if (round->thread_active) {
        return;
    }

#ifdef AIWATCH_HAVE_VOSK
    asr_model_close(round->asr_model);
#endif
    round->asr_model = NULL;
}

int voice_round_start(struct voice_round *round, const char *device,
                      const char *question_path, const char *reply_path)
{
    if (round->thread_active) {
        return -EBUSY;
    }
    if (device == NULL || question_path == NULL || reply_path == NULL) {
        return -EINVAL;
    }

    round->device = device;
    round->question_path = question_path;
    round->reply_path = reply_path;
    round->transcript[0] = '\0';
    atomic_store(&round->interrupted, false);
    atomic_store(&round->state, VOICE_ROUND_RECORDING);

    int status = pthread_create(&round->thread, NULL, run_voice_round, round);
    if (status != 0) {
        round->result = -status;
        atomic_store(&round->state, VOICE_ROUND_FAILED);
        return -status;
    }

    round->thread_active = true;
    return 0;
}

enum voice_round_state voice_round_get_state(const struct voice_round *round)
{
    return (enum voice_round_state)atomic_load(&round->state);
}

int voice_round_join(struct voice_round *round)
{
    if (round->thread_active) {
        int status = pthread_join(round->thread, NULL);
        if (status != 0) {
            return -status;
        }
        round->thread_active = false;
    }

    return round->result;
}
