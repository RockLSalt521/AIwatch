#ifndef AIWATCH_VOICE_ROUND_H
#define AIWATCH_VOICE_ROUND_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>

enum { VOICE_TRANSCRIPT_CAPACITY = 4096 };

enum voice_round_state {
    VOICE_ROUND_IDLE,
    VOICE_ROUND_RECORDING,
    VOICE_ROUND_FINISHING,
    VOICE_ROUND_CANCELING,
    VOICE_ROUND_TRANSCRIBING,
    VOICE_ROUND_PREPARING_REPLY,
    VOICE_ROUND_PLAYING,
    VOICE_ROUND_DONE,
    VOICE_ROUND_CANCELED,
    VOICE_ROUND_TRANSCRIPTION_FAILED,
    VOICE_ROUND_REPLY_FAILED,
    VOICE_ROUND_FAILED,
};

struct asr_model;

struct voice_round {
    pthread_t thread;
    atomic_int state;
    atomic_bool interrupted;
    bool thread_active;
    const char *device;
    const char *question_path;
    const char *reply_path;
    const char *asr_model_path;
    struct asr_model *asr_model;
    char transcript[VOICE_TRANSCRIPT_CAPACITY];
    int result;
};

/* 由主线程初始化，在后台线程回收后释放模型。 */
void voice_round_init(struct voice_round *round, const char *asr_model_path);
void voice_round_deinit(struct voice_round *round);

bool voice_round_uses_asr(const struct voice_round *round);

/* 传入的字符串须保持有效直到线程回收。启用 ASR 时，reply_path 用于保存合成的 WAV。 */
int voice_round_start(struct voice_round *round, const char *device,
                      const char *question_path, const char *reply_path);

enum voice_round_state voice_round_get_state(const struct voice_round *round);
bool voice_round_request_finish(struct voice_round *round);
bool voice_round_request_cancel(struct voice_round *round);
/* 闹钟优先，录音、转写、合成及播放期间均可发出中断。 */
void voice_round_interrupt(struct voice_round *round);
int voice_round_join(struct voice_round *round);

#endif
