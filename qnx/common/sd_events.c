/* SafeDose - audit event ring and JSON encoding. */
#include "sd_events.h"
#include <stdio.h>
#include <string.h>

void sd_ering_init(sd_ering_t *r, uint32_t first_id)
{
    memset(r, 0, sizeof *r);
    r->next_id = first_id ? first_id : 1u;
}

uint32_t sd_ering_push(sd_ering_t *r, const sd_event_t *e)
{
    uint32_t id = r->next_id++;
    sd_event_t *slot = &r->ev[id % SD_EVENT_RING];
    *slot = *e;
    slot->id = id;
    slot->detail[SD_DETAIL_LEN - 1] = '\0';
    return id;
}

uint32_t sd_ering_last_id(const sd_ering_t *r)
{
    return r->next_id > 1u ? r->next_id - 1u : 0u;
}

uint32_t sd_ering_since(const sd_ering_t *r, uint32_t since_id, sd_event_t *out, uint32_t max)
{
    uint32_t last = sd_ering_last_id(r);
    if (last == 0u || since_id >= last || max == 0u)
        return 0;
    uint32_t oldest = last >= SD_EVENT_RING ? last - SD_EVENT_RING + 1u : 1u;
    uint32_t first = since_id + 1u > oldest ? since_id + 1u : oldest;
    /* events before the first id stored in this ring are not available */
    const sd_event_t *probe = &r->ev[first % SD_EVENT_RING];
    if (probe->id != first) {
        while (first <= last && r->ev[first % SD_EVENT_RING].id != first)
            first++;
    }
    uint32_t n = 0;
    for (uint32_t id = first; id <= last && n < max; id++)
        out[n++] = r->ev[id % SD_EVENT_RING];
    return n;
}

size_t sd_json_escape(const char *in, char *out, size_t outlen)
{
    size_t o = 0;
    if (outlen == 0)
        return 0;
    for (const unsigned char *p = (const unsigned char *)in; p && *p; p++) {
        char tmp[8];
        const char *rep = NULL;
        if (*p == '"') rep = "\\\"";
        else if (*p == '\\') rep = "\\\\";
        else if (*p == '\n') rep = "\\n";
        else if (*p < 0x20 || *p >= 0x7f) { snprintf(tmp, sizeof tmp, "\\u%04x", *p); rep = tmp; }
        size_t need = rep ? strlen(rep) : 1u;
        if (o + need >= outlen)
            break;
        if (rep) { memcpy(out + o, rep, need); o += need; }
        else out[o++] = (char)*p;
    }
    out[o] = '\0';
    return o;
}

int sd_event_json(const sd_event_t *e, char *buf, size_t len)
{
    char det[SD_DETAIL_LEN * 6 + 1];
    char safe[SD_DETAIL_LEN];
    memcpy(safe, e->detail, SD_DETAIL_LEN);
    safe[SD_DETAIL_LEN - 1] = '\0';
    sd_json_escape(safe, det, sizeof det);
    int n = snprintf(buf, len,
        "{\"id\":%u,\"t_ms\":%llu,\"type\":\"%s\",\"from\":\"%s\",\"to\":\"%s\","
        "\"reason\":\"%s\",\"reason_text\":\"%s\",\"rule\":%u,\"seq\":%u,"
        "\"flow_milli\":%d,\"value_milli\":%d,\"detail\":\"%s\"}",
        (unsigned)e->id, (unsigned long long)e->t_ms,
        sd_event_type_name((sd_event_type_t)e->type),
        sd_state_name((sd_state_t)e->state_from), sd_state_name((sd_state_t)e->state_to),
        sd_reason_name((sd_reason_t)e->reason), sd_reason_text((sd_reason_t)e->reason),
        (unsigned)e->rule, (unsigned)e->sample_seq, (int)e->flow_milli, (int)e->value_milli, det);
    if (n < 0 || (size_t)n >= len)
        return -1;
    return n;
}
