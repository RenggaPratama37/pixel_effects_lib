#ifndef SMOOTHING_H
#define SMOOTHING_H

#ifdef __cplusplus
extern "C" {
#endif

// Smoothing: box blur 3x3, in-place, int32 RGB, strength = jumlah iterasi
void smoothing_effect(int* pixels, int width, int height, int strength);

#ifdef __cplusplus
}
#endif

#endif // SMOOTHING_H
