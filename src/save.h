/*
 * ORRERY -- by Synth Centric
 * The save-slot format: a versioned little-endian binary with a checksum.
 * It stores what was played (ring gestures, momentum, tuning, samples, key,
 * scale, tempo, generator settings), never any random state: there are no
 * seeds in ORRERY.
 *
 *   'O' 'R' 'R' 'Y'  u16 version  u32 payload length  payload  u32 FNV-1a
 */
#ifndef ORR_SAVE_H
#define ORR_SAVE_H

#include "music.h"

#define SAVE_VERSION 4      /* 4: DRUMS; 3: SILT's pond; 2: nine generators; 1 (five) still loads */
#define SAVE_MAX_BYTES (16 + 32 + 2 + POND_W * POND_H + 3 + DR_COUNT * DR_STEPS + ORR_RINGS * (24 + ORR_MAX_RING_FRAMES * 4 + ORR_SAMPLE_LEN * 2))

/* returns bytes written (0 if buf is too small) */
int save_write(const piece_t *p, uint32_t date, uint8_t *buf, int cap);

/* returns 1 and fills p (and *date) if buf holds a valid save */
int save_read(piece_t *p, uint32_t *date, const uint8_t *buf, int len);

uint32_t save_fnv(const uint8_t *b, int n);

#endif
