#define _POSIX_C_SOURCE 200809L

#include "tts_service.h"

#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include <sndfile.h>

extern char **environ;

/* eSpeak NG 1.50 的 WAV 路径参数最多保留 199 字节。 */
enum { ESPEAK_WAV_PATH_CAPACITY = 200 };

static int run_espeak(const char *text, char *wav_path)
{
    char *const args[] = {
        "espeak-ng", "-v", "cmn+f3", "-b", "1", "-s", "190",
        "-w", wav_path, "--", (char *)text, NULL,
    };

    /* 直接传入参数，让答案文本作为一个参数交给合成器。 */
    pid_t child;
    int status = posix_spawnp(&child, args[0], NULL, NULL, args, environ);
    if (status != 0) {
        return -status;
    }

    int child_status;
    while (waitpid(child, &child_status, 0) < 0) {
        if (errno != EINTR) {
            return -errno;
        }
    }

    return WIFEXITED(child_status) && WEXITSTATUS(child_status) == 0
               ? 0
               : -EIO;
}

static int check_wav(const char *path)
{
    SF_INFO info = {0};
    SNDFILE *wav = sf_open(path, SFM_READ, &info);
    if (wav == NULL) {
        return -EIO;
    }

    if (sf_close(wav) != 0 || (info.format & SF_FORMAT_TYPEMASK) != SF_FORMAT_WAV) {
        return -EIO;
    }
    return info.frames > 0 ? 0 : -ENODATA;
}

int tts_synthesize_wav(const char *text, const char *wav_path)
{
    if (text == NULL || text[0] == '\0' || wav_path == NULL || wav_path[0] == '\0') {
        return -EINVAL;
    }

    char temp_path[ESPEAK_WAV_PATH_CAPACITY];
    const char *prefix = wav_path[0] == '/' ? "" : "./";
    int length = snprintf(temp_path, sizeof temp_path, "%s%s.tmp-XXXXXX",
                          prefix, wav_path);
    if (length < 0) {
        return -EIO;
    }
    if ((size_t)length >= sizeof temp_path) {
        return -ENAMETOOLONG;
    }

    int fd = mkstemp(temp_path);
    if (fd < 0) {
        return -errno;
    }

    /* 先写临时文件，合成和检查都成功后再发布回复 WAV。 */
    int status = close(fd) < 0 ? -errno : run_espeak(text, temp_path);
    if (status == 0) {
        status = check_wav(temp_path);
    }
    if (status == 0 && rename(temp_path, wav_path) < 0) {
        status = -errno;
    }
    if (status < 0) {
        unlink(temp_path);
    }

    return status;
}