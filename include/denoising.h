#ifndef DENOISING_H
#define DENOISING_H

#ifdef __cplusplus
extern "C" {
#endif

// Denoising: median filter, in-place, int32 RGB
void denoising_effect(int* pixels, int width, int height, int filter_size);

#ifdef __cplusplus
}
#endif

#endif // DENOISING_H
