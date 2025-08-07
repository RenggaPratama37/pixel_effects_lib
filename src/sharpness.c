#include "sharpness.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

// Helper function to get pixel safely with edge handling
static int get_pixel(const int* pixels, int width, int height, int x, int y) {
    if (x < 0) x = 0;
    if (x >= width) x = width - 1;
    if (y < 0) y = 0;
    if (y >= height) y = height - 1;
    return pixels[y * width + x];
}

// Helper to analyze image characteristics for auto mode
static double analyze_image_sharpness(const int* pixels, int width, int height) {
    double total_edge = 0.0;
    int samples = width * height / 100; // Sample 1% of pixels
    if (samples < 100) samples = 100;
    if (samples > 10000) samples = 10000;

    for (int i = 0; i < samples; i++) {
        int x = rand() % (width - 2) + 1;
        int y = rand() % (height - 2) + 1;

        // Calculate local gradient
        int center = get_pixel(pixels, width, height, x, y);
        int left = get_pixel(pixels, width, height, x-1, y);
        int right = get_pixel(pixels, width, height, x+1, y);
        int top = get_pixel(pixels, width, height, x, y-1);
        int bottom = get_pixel(pixels, width, height, x, y+1);

        // Calculate edge strength using Sobel-like operator
        double gx = ((right >> 16 & 0xFF) - (left >> 16 & 0xFF)) / 255.0;
        double gy = ((bottom >> 16 & 0xFF) - (top >> 16 & 0xFF)) / 255.0;
        
        total_edge += sqrt(gx*gx + gy*gy);
    }

    return total_edge / samples;
}

void sharpness_effect(int* pixels, int width, int height, int strength) {
    if (!pixels || width <= 0 || height <= 0) return;

    // Auto mode: analyze image and set appropriate strength
    if (strength <= 0) {
        double edge_level = analyze_image_sharpness(pixels, width, height);
        if (edge_level < 0.1) {
            strength = 70; // Low detail image
        } else if (edge_level < 0.2) {
            strength = 50; // Medium detail
        } else {
            strength = 30; // High detail
        }
    }

    // Clamp strength to valid range
    if (strength > 100) strength = 100;
    double sharp_factor = strength / 100.0;

    // Allocate output buffer
    int* output = (int*)malloc(width * height * sizeof(int));
    if (!output) return;

    // Gaussian 3x3 kernel
    const int gauss[3][3] = {
        {1, 2, 1},
        {2, 4, 2},
        {1, 2, 1}
    };
    const int gauss_sum = 16;
    // Laplacian 3x3 kernel
    const int lap[3][3] = {
        {0, -1, 0},
        {-1, 4, -1},
        {0, -1, 0}
    };
    // Parameter blending
    double alpha = sharp_factor; // unsharp masking
    double beta = 0.25 * sharp_factor; // laplacian boost, bisa diatur

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            // Gaussian blur
            int sum_r = 0, sum_g = 0, sum_b = 0;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    int pixel = get_pixel(pixels, width, height, x + dx, y + dy);
                    int k = gauss[dy+1][dx+1];
                    sum_r += ((pixel >> 16) & 0xFF) * k;
                    sum_g += ((pixel >> 8) & 0xFF) * k;
                    sum_b += (pixel & 0xFF) * k;
                }
            }
            int blur_r = sum_r / gauss_sum;
            int blur_g = sum_g / gauss_sum;
            int blur_b = sum_b / gauss_sum;

            // Laplacian
            int lap_r = 0, lap_g = 0, lap_b = 0;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    int pixel = get_pixel(pixels, width, height, x + dx, y + dy);
                    int k = lap[dy+1][dx+1];
                    lap_r += ((pixel >> 16) & 0xFF) * k;
                    lap_g += ((pixel >> 8) & 0xFF) * k;
                    lap_b += (pixel & 0xFF) * k;
                }
            }

            int center = pixels[y * width + x];
            int cr = (center >> 16) & 0xFF;
            int cg = (center >> 8) & 0xFF;
            int cb = center & 0xFF;

            // Unsharp masking + Laplacian
            int new_r = (int)(cr + alpha * (cr - blur_r) + beta * lap_r);
            int new_g = (int)(cg + alpha * (cg - blur_g) + beta * lap_g);
            int new_b = (int)(cb + alpha * (cb - blur_b) + beta * lap_b);

            // Clamp values
            if (new_r > 255) new_r = 255; if (new_r < 0) new_r = 0;
            if (new_g > 255) new_g = 255; if (new_g < 0) new_g = 0;
            if (new_b > 255) new_b = 255; if (new_b < 0) new_b = 0;

            output[y * width + x] = (new_r << 16) | (new_g << 8) | new_b;
        }
    }

    memcpy(pixels, output, width * height * sizeof(int));
    free(output);
}
