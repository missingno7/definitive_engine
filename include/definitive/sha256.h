#ifndef DEFINITIVE_SHA256_H
#define DEFINITIVE_SHA256_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Writes a 32-byte digest. Input may be null when size is zero. */
void def_sha256(const void* input, size_t size, uint8_t digest[32]);

#ifdef __cplusplus
}
#endif

#endif
