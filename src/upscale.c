
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef _OPENMP
#include <omp.h>
#endif

#define LANCZOS_A 3
#define KERNEL_TABLE_SIZE 1024
#define KERNEL_SCALE 1000.0

static inline int clamp(int value) {
    return value < 0 ? 0 : (value > 255 ? 255 : value);
}

// Cached kernel weights
static int* kernel_table = NULL;

// Initialize kernel lookup table
static void init_kernel_table() {
    if (kernel_table) return;
    kernel_table = (int*)malloc(KERNEL_TABLE_SIZE * sizeof(int));
    if (!kernel_table) return;

    for (int i = 0; i < KERNEL_TABLE_SIZE; i++) {
        double x = (double)i * LANCZOS_A / (KERNEL_TABLE_SIZE - 1);
        if (x == 0.0) {
            kernel_table[i] = KERNEL_SCALE;
        } else if (x >= -LANCZOS_A && x <= LANCZOS_A) {
            double pix = M_PI * x;
            kernel_table[i] = (int)(KERNEL_SCALE * (LANCZOS_A * sin(pix) * sin(pix / LANCZOS_A)) / (pix * pix));
        } else {
            kernel_table[i] = 0;
        }
    }
}

// Fast kernel lookup
static inline int fast_kernel(double x) {
    if (!kernel_table) return 0;
    x = fabs(x);
    if (x >= LANCZOS_A) return 0;
    int idx = (int)(x * (KERNEL_TABLE_SIZE - 1) / LANCZOS_A);
    return kernel_table[idx];
}

// Get pixel safely (edge repeat)
static int get_pixel(const int* input, int width, int height, int x, int y) {
    if (x < 0) x = 0;
    if (x >= width) x = width - 1;
    if (y < 0) y = 0;
    if (y >= height) y = height - 1;
    return input[y * width + x];
}

// Optimized Lanczos resample (generic, scale >= 2)
void upscaleNxN(const int* in, int width, int height, int* out, int scale) {
    if (!in || !out || scale < 2 || width <= 0 || height <= 0) return;
    
    // Initialize kernel table if needed
    init_kernel_table();
    if (!kernel_table) return;

    int out_w = width * scale;
    int out_h = height * scale;
    
    // Pre-calculate y-coordinates and weights
    double* src_ys = (double*)malloc(out_h * sizeof(double));
    int* sy_lookup = (int*)malloc(out_h * sizeof(int));
    if (!src_ys || !sy_lookup) {
        free(src_ys);
        free(sy_lookup);
        return;
    }
    
    for (int y = 0; y < out_h; y++) {
        src_ys[y] = (double)y / scale;
        sy_lookup[y] = (int)src_ys[y];
    }

    // Process image in parallel chunks
    #pragma omp parallel for schedule(dynamic) if(out_h * out_w >= 262144) // 512x512
    for (int y = 0; y < out_h; y++) {
        double src_y = src_ys[y];
        int sy = sy_lookup[y];
        
        // Pre-calculate y-weights for this row
        int wy_cache[2 * LANCZOS_A + 1];
        for (int j = -LANCZOS_A + 1; j <= LANCZOS_A; j++) {
            wy_cache[j + LANCZOS_A - 1] = fast_kernel(src_y - (sy + j));
        }

        for (int x = 0; x < out_w; x++) {
            double src_x = (double)x / scale;
            int sx = (int)src_x;
            
            // Pre-calculate x-weights
            int wx_cache[2 * LANCZOS_A + 1];
            for (int i = -LANCZOS_A + 1; i <= LANCZOS_A; i++) {
                wx_cache[i + LANCZOS_A - 1] = fast_kernel(src_x - (sx + i));
            }
            
            int sum_r = 0, sum_g = 0, sum_b = 0, sum_w = 0;
            
            // Optimized inner loop with fixed bounds and cached weights
            for (int j = -LANCZOS_A + 1; j <= LANCZOS_A; j++) {
                int wy = wy_cache[j + LANCZOS_A - 1];
                if (wy == 0) continue;
                
                for (int i = -LANCZOS_A + 1; i <= LANCZOS_A; i++) {
                    int wx = wx_cache[i + LANCZOS_A - 1];
                    if (wx == 0) continue;
                    
                    int w = (wx * wy) / KERNEL_SCALE;
                    if (w == 0) continue;
                    
                    int px = get_pixel(in, width, height, sx + i, sy + j);
                    sum_r += w * ((px >> 16) & 0xFF);
                    sum_g += w * ((px >> 8) & 0xFF);
                    sum_b += w * (px & 0xFF);
                    sum_w += w;
                }
            }
            
            if (sum_w == 0) sum_w = 1;
            // sum_r, sum_g, sum_b sudah dalam satuan kernel, tidak perlu dikali KERNEL_SCALE lagi
            int r = clamp(sum_r / sum_w);
            int g = clamp(sum_g / sum_w);
            int b = clamp(sum_b / sum_w);
            out[y * out_w + x] = (r << 16) | (g << 8) | b;
        }
    }
}
