#ifndef DEFINITIVE_SOUND_ORIGIN_H
#define DEFINITIVE_SOUND_ORIGIN_H

#include <stdint.h>

typedef enum DefSoundOriginKind {
    DEF_SOUND_UNKNOWN, DEF_SOUND_OBJECT, DEF_SOUND_INTERFACE, DEF_SOUND_MUSIC
} DefSoundOriginKind;

/* A value copied into a start event while its source still exists. */
typedef struct DefSoundOrigin {
    DefSoundOriginKind kind;
    uint32_t slot;
    uint64_t generation, epoch, definition;
    double x, y;
} DefSoundOrigin;

#ifdef __cplusplus
#define DEF_SOUND_INIT DefSoundOrigin
#else
#define DEF_SOUND_INIT (DefSoundOrigin)
#endif

static inline DefSoundOrigin def_sound_origin(DefSoundOriginKind kind) {
    return DEF_SOUND_INIT{kind, 0, 0, 0, 0, 0, 0};
}

static inline DefSoundOrigin def_sound_object(uint32_t slot, uint64_t generation, uint64_t epoch,
                                              uint64_t definition, double x, double y) {
    return DEF_SOUND_INIT{DEF_SOUND_OBJECT, slot, generation, epoch, definition, x, y};
}

#undef DEF_SOUND_INIT
#endif
