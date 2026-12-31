/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "chip.h"
#include "opl3.h"
#include <stdlib.h>

struct nuked_opl3 { opl3_chip state; };

nuked_opl3 *nuked_opl3_create(void)
{
    return malloc(sizeof(nuked_opl3));
}

void nuked_opl3_destroy(nuked_opl3 *chip)
{
    free(chip);
}

int nuked_opl3_reset(nuked_opl3 *chip, uint32_t rate)
{
    const uint64_t ratio = ((uint64_t)rate << 10) / 49716;
    /* OPL3_Reset shifts a uint32_t and the interpolator uses signed int32_t. */
    if (rate > (UINT32_MAX >> 10) || !ratio || ratio > INT32_MAX / 32768)
        return 0;
    OPL3_Reset(&chip->state, rate);
    return 1;
}

void nuked_opl3_write(nuked_opl3 *chip, uint16_t reg, uint8_t value, int buffered)
{
    if (buffered)
        OPL3_WriteRegBuffered(&chip->state, reg, value);
    else
        OPL3_WriteReg(&chip->state, reg, value);
}

void nuked_opl3_stereo(nuked_opl3 *chip, int16_t *samples, uint32_t frames)
{
    OPL3_GenerateStream(&chip->state, samples, frames);
}
