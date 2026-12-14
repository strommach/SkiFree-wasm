#ifndef SKIFREE_ASSETS_H
#define SKIFREE_ASSETS_H

#include <stdint.h>

#define NUM_BITMAPS 89

typedef struct {
    int16_t width;
    int16_t height;
    uint32_t offset;
} SpriteBitmap;

extern const uint32_t g_palette[19];
extern const SpriteBitmap g_bitmaps[NUM_BITMAPS + 1];
extern const uint8_t g_bitmap_pixels[85650];
extern const char * const g_strings[18];

#endif
