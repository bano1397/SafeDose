#ifndef SD_LOG_H
#define SD_LOG_H
#include <sys/slog2.h>
void sd_log_init(const char *name);
void sd_log(int level, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#define SD_LOGI(...) sd_log(SLOG2_INFO, __VA_ARGS__)
#define SD_LOGW(...) sd_log(SLOG2_WARNING, __VA_ARGS__)
#define SD_LOGE(...) sd_log(SLOG2_ERROR, __VA_ARGS__)
#endif
