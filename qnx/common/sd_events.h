#ifndef SD_EVENTS_H
#define SD_EVENTS_H
/* SafeDose - audit event ring buffer and JSON encoding (SR-14). Pure C. */
#include "sd_types.h"

#define SD_EVENT_RING 512u

typedef struct {
    sd_event_t ev[SD_EVENT_RING];
    uint32_t   next_id;   /* id the next pushed event receives (starts at 1) */
} sd_ering_t;

void     sd_ering_init(sd_ering_t *r, uint32_t first_id);
/* Stores a copy, assigns and returns its id. */
uint32_t sd_ering_push(sd_ering_t *r, const sd_event_t *e);
/* Copies up to max events with id > since_id, oldest first. Returns count. */
uint32_t sd_ering_since(const sd_ering_t *r, uint32_t since_id, sd_event_t *out, uint32_t max);
/* Newest id stored (0 if empty). */
uint32_t sd_ering_last_id(const sd_ering_t *r);

/* One event as a single JSON object (no newline). Returns length or -1 if truncated. */
int sd_event_json(const sd_event_t *e, char *buf, size_t len);
/* JSON string escaping for untrusted or free text; always NUL-terminates. */
size_t sd_json_escape(const char *in, char *out, size_t outlen);

#endif
