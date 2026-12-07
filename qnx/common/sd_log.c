/* SafeDose - logging to the QNX system logger (slog2) and stderr. */
#include "sd_log.h"
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/slog2.h>

static slog2_buffer_t g_buf;
static int g_ok;

void sd_log_init(const char *name)
{
    slog2_buffer_set_config_t cfg = {0};
    cfg.buffer_set_name = name;
    cfg.num_buffers = 1;
    cfg.verbosity_level = SLOG2_INFO;
    cfg.buffer_config[0].buffer_name = name;
    cfg.buffer_config[0].num_pages = 4;
    g_ok = (slog2_register(&cfg, &g_buf, 0) == 0);
}

void sd_log(int level, const char *fmt, ...)
{
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (g_ok)
        slog2c(g_buf, 0, (uint8_t)level, line);
    fprintf(stderr, "%s\n", line);
}
