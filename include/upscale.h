#ifndef UPSCALE_H
#define UPSCALE_H

#ifdef __cplusplus
extern "C" {
#endif

void upscaleNxN(const int* in, int width, int height, int* out, int scale); // scale: 2,4,8,16

#ifdef __cplusplus
}
#endif

#endif // UPSCALE_H
