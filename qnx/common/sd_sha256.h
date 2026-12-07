#ifndef SD_SHA256_H
#define SD_SHA256_H
#include <stddef.h>
#include <stdint.h>
typedef struct { uint32_t h[8]; uint64_t len; uint8_t buf[64]; size_t n; } sd_sha256_t;
void sd_sha256_init(sd_sha256_t *c);
void sd_sha256_update(sd_sha256_t *c, const void *data, size_t len);
void sd_sha256_final(sd_sha256_t *c, uint8_t out[32]);
void sd_hmac_sha256(const void *key, size_t klen, const void *msg, size_t mlen, uint8_t out[32]);
/* lower-case hex; out must hold 2n+1 bytes */
void sd_hex(const uint8_t *in, size_t n, char *out);
#endif
