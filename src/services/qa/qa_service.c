#include "qa_service.h"
#include "services/time/time_service.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

enum question_kind {
    QUESTION_UNKNOWN,
    QUESTION_TIME,
    QUESTION_WEEKDAY,
    QUESTION_DATE,
};

static const char *skip_spaces(const char *text)
{
    while (isspace((unsigned char)*text)) {
        ++text;
    }
    return text;
}

static bool matches_phrase(const char *question, const char *phrase)
{
    /* 匹配时跳过 Vosk 插入的空格，保留原始转写文本。 */
    for (; *phrase != '\0'; ++phrase, ++question) {
        question = skip_spaces(question);
        if (*question != *phrase) {
            return false;
        }
    }

    question = skip_spaces(question);
    if (*question == '?' || *question == '.') {
        ++question;
    } else if (strncmp(question, "？", sizeof "？" - 1) == 0 ||
               strncmp(question, "。", sizeof "。" - 1) == 0) {
        question += sizeof "？" - 1;
    }

    return *skip_spaces(question) == '\0';
}

static enum question_kind classify_question(const char *question)
{
    static const char *const fillers[] = {"呀", "啊", "嗯", "呃"};
    static const struct {
        const char *phrase;
        enum question_kind kind;
    } questions[] = {
        {"现在几点了", QUESTION_TIME},
        {"现在几点", QUESTION_TIME},
        {"几点了", QUESTION_TIME},
        {"今天星期几", QUESTION_WEEKDAY},
        {"今天是星期几", QUESTION_WEEKDAY},
        {"今天周几", QUESTION_WEEKDAY},
        {"今天几号", QUESTION_DATE},
        {"今天是几号", QUESTION_DATE},
        {"今天几月几号", QUESTION_DATE},
    };

    /* 允许开头带一个语气词，例如「呀 现在 几点 了」。 */
    for (size_t i = 0; i < sizeof fillers / sizeof fillers[0]; ++i) {
        size_t length = strlen(fillers[i]);
        if (strncmp(question, fillers[i], length) == 0) {
            question += length;
            break;
        }
    }

    for (size_t i = 0; i < sizeof questions / sizeof questions[0]; ++i) {
        if (matches_phrase(question, questions[i].phrase)) {
            return questions[i].kind;
        }
    }
    return QUESTION_UNKNOWN;
}

int qa_service_answer(const char *question, char *answer, size_t capacity)
{
    if (answer == NULL || capacity == 0) {
        return -EINVAL;
    }
    answer[0] = '\0';

    if (question == NULL) {
        return -EINVAL;
    }
    question = skip_spaces(question);
    if (*question == '\0') {
        return -EINVAL;
    }

    enum question_kind kind = classify_question(question);
    struct tm local = {0};
    if (kind != QUESTION_UNKNOWN && !time_service_read_local(&local)) {
        return -EIO;
    }

    static const char *const weekdays[] = {
        "星期日", "星期一", "星期二", "星期三",
        "星期四", "星期五", "星期六",
    };

    int length;
    switch (kind) {
    case QUESTION_TIME:
        length = snprintf(answer, capacity, "现在是%d点%02d分。",
                          local.tm_hour, local.tm_min);
        break;
    case QUESTION_WEEKDAY:
        length = snprintf(answer, capacity, "今天是%s。",
                          weekdays[local.tm_wday]);
        break;
    case QUESTION_DATE:
        length = snprintf(answer, capacity, "今天是%d月%d日。",
                          local.tm_mon + 1, local.tm_mday);
        break;
    default:
        length = snprintf(answer, capacity, "我目前可以回答时间、星期和日期。");
        break;
    }

    if (length < 0 || (size_t)length >= capacity) {
        answer[0] = '\0';
        return length < 0 ? -EIO : -ENOSPC;
    }

    return kind == QUESTION_UNKNOWN ? QA_ANSWER_UNSUPPORTED : QA_ANSWER_OK;
}