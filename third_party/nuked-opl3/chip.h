/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef DEFINITIVE_NUKED_OPL3_CHIP_H
#define DEFINITIVE_NUKED_OPL3_CHIP_H

#include <stdint.h>

#if defined(_WIN32)
#if defined(NUKED_OPL3_BUILD)
#define NUKED_OPL3_API __declspec(dllexport)
#else
#define NUKED_OPL3_API __declspec(dllimport)
#endif
#else
#define NUKED_OPL3_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Replacement ABI. The allocation and layout belong to the shared library. */
typedef struct nuked_opl3 nuked_opl3;
NUKED_OPL3_API nuked_opl3 *nuked_opl3_create(void);
NUKED_OPL3_API void nuked_opl3_destroy(nuked_opl3 *chip);
/* Return zero for an unsupported rate and leave the chip unchanged. */
NUKED_OPL3_API int nuked_opl3_reset(nuked_opl3 *chip, uint32_t rate);
NUKED_OPL3_API void nuked_opl3_write(nuked_opl3 *chip, uint16_t reg, uint8_t value, int buffered);
NUKED_OPL3_API void nuked_opl3_stereo(nuked_opl3 *chip, int16_t *samples, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif
