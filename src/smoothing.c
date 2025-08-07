#include "smoothing.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

// Smoothing sederhana (box blur 3x3, in-place, int32 RGB)
void smoothing_effect(int* pixels, int width, int height, int strength) {
    int* temp = (int*)malloc(width * height * sizeof(int));
    if (!temp) {
        fprintf(stderr, "Memory allocation failed\n");
        return;
    }
    // Bilateral filter parameters
    double sigma_spatial, sigma_range;
    int radius;
    if (strength < 0) {
        // Auto mode: adaptif
        sigma_spatial = 1.2;
        sigma_range = 18.0;
        radius = 2;
    } else {
        // Manual mode: strength 1-100
        double t = strength / 100.0;
        sigma_spatial = 0.8 + t * 2.0; // 0.8 - 2.8
        sigma_range = 8.0 + t * 32.0;  // 8 - 40
        radius = (int)(sigma_spatial * 1.5 + 0.5);
        if (radius < 1) radius = 1;
        if (radius > 4) radius = 4;
    }
    double gauss_spatial[9][9];
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            gauss_spatial[dy+radius][dx+radius] = exp(-(dx*dx + dy*dy) / (2.0 * sigma_spatial * sigma_spatial));
        }
    }
    int iter = (strength < 0) ? 2 : 1;
    for (int it = 0; it < iter; it++) {
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                int center = pixels[y * width + x];
                int cr = (center >> 16) & 0xFF;
                int cg = (center >> 8) & 0xFF;
                int cb = center & 0xFF;
                double sum_r = 0, sum_g = 0, sum_b = 0, sum_w = 0;
                for (int dy = -radius; dy <= radius; dy++) {
                    int ny = y + dy;
                    if (ny < 0 || ny >= height) continue;
                    for (int dx = -radius; dx <= radius; dx++) {
                        int nx = x + dx;
                        if (nx < 0 || nx >= width) continue;
                        int pixel = pixels[ny * width + nx];
                        int pr = (pixel >> 16) & 0xFF;
                        int pg = (pixel >> 8) & 0xFF;
                        int pb = pixel & 0xFF;
                        double dr = pr - cr;
                        double dg = pg - cg;
                        double db = pb - cb;
                        double color_dist2 = dr*dr + dg*dg + db*db;
                        double w = gauss_spatial[dy+radius][dx+radius] * exp(-color_dist2 / (2.0 * sigma_range * sigma_range));
                        sum_r += pr * w;
                        sum_g += pg * w;
                        sum_b += pb * w;
                        sum_w += w;
                    }
                }
                int nr = (int)(sum_r / sum_w + 0.5);
                int ng = (int)(sum_g / sum_w + 0.5);
                int nb = (int)(sum_b / sum_w + 0.5);
                if (nr > 255) nr = 255; if (nr < 0) nr = 0;
                if (ng > 255) ng = 255; if (ng < 0) ng = 0;
                if (nb > 255) nb = 255; if (nb < 0) nb = 0;
                temp[y * width + x] = (nr << 16) | (ng << 8) | nb;
            }
        }
        memcpy(pixels, temp, width * height * sizeof(int));
    }
    free(temp);
}
