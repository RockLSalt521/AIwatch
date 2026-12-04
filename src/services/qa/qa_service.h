#ifndef AIWATCH_QA_SERVICE_H
#define AIWATCH_QA_SERVICE_H

#include <stddef.h>

enum qa_answer_status {
    QA_ANSWER_OK = 0,
    QA_ANSWER_UNSUPPORTED = 1,
};

/* answer 由调用方提供。超出范围时写入提示，执行失败时返回负 errno。 */
int qa_service_answer(const char *question, char *answer, size_t capacity);

#endif