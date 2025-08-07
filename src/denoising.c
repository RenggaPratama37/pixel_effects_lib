#include "denoising.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

// Comparison function for qsort
static int compare_int(const void* a, const void* b) {
    return (*(int*)a - *(int*)b);
}

// Optimized sorting for small arrays
static void insertion_sort(int* arr, int n) {
    for (int i = 1; i < n; i++) {
        int key = arr[i];
        int j = i - 1;
        while (j >= 0 && arr[j] > key) {
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }
}

// Edge detection helper
static double detect_edge(const int* pixels, int width, int height, int x, int y) {
    if (x <= 0 || x >= width-1 || y <= 0 || y >= height-1) return 0.0;
    
    int center = pixels[y * width + x];
    int cr = (center >> 16) & 0xFF;
    int cg = (center >> 8) & 0xFF;
    int cb = center & 0xFF;
    
    double max_grad = 0.0;
    for (int dy = -1; dy <= 1; dy += 2) {
        for (int dx = -1; dx <= 1; dx += 2) {
            int pixel = pixels[(y+dy) * width + (x+dx)];
            int pr = (pixel >> 16) & 0xFF;
            int pg = (pixel >> 8) & 0xFF;
            int pb = pixel & 0xFF;
            
            double grad = sqrt(
                (pr-cr)*(pr-cr) +
                (pg-cg)*(pg-cg) +
                (pb-cb)*(pb-cb)
            ) / 441.67; // normalized by sqrt(3 * 255^2)
            
            if (grad > max_grad) max_grad = grad;
        }
    }
    return max_grad;
}

// Calculate local structure tensor
static void calculate_structure_tensor(const int* pixels, int width, int height, int x, int y, double* coherence) {
    if (x <= 1 || x >= width-2 || y <= 1 || y >= height-2) {
        *coherence = 0.0;
        return;
    }
    
    double gxx = 0.0, gyy = 0.0, gxy = 0.0;
    for (int c = 0; c < 3; c++) {
        int shift = (2-c) * 8;
        double gx = 0.0, gy = 0.0;
        
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                int val = (pixels[(y+dy) * width + (x+dx)] >> shift) & 0xFF;
                gx += val * dx;
                gy += val * dy;
            }
        }
        
        gxx += gx * gx;
        gyy += gy * gy;
        gxy += gx * gy;
    }
    
    double lambda1 = 0.5 * ((gxx + gyy) + sqrt((gxx-gyy)*(gxx-gyy) + 4*gxy*gxy));
    double lambda2 = 0.5 * ((gxx + gyy) - sqrt((gxx-gyy)*(gxx-gyy) + 4*gxy*gxy));
    
    *coherence = lambda2 > 0.0001 ? lambda1/lambda2 : 0.0;
}

// Advanced noise analysis
static void analyze_image_characteristics(const int* pixels, int width, int height,
                                       double* noise_level, double* detail_level, double* texture_level) {
    int sample_size = (width * height) / 50; // 2% sampling
    if (sample_size < 200) sample_size = 200;
    if (sample_size > 20000) sample_size = 20000;
    
    double noise_sum = 0.0;
    double detail_sum = 0.0;
    double texture_sum = 0.0;
    int valid_samples = 0;
    
    // Use fixed seed for reproducible results
    srand(width * height);
    
    for (int i = 0; i < sample_size; i++) {
        int x = rand() % (width - 4) + 2;
        int y = rand() % (height - 4) + 2;
        
        // Edge strength
        double edge = detect_edge(pixels, width, height, x, y);
        
        // Local structure analysis
        double coherence;
        calculate_structure_tensor(pixels, width, height, x, y, &coherence);
        
        // Local variance analysis (5x5 window)
        double local_mean[3] = {0}, local_var[3] = {0};
        int count = 0;
        
        for (int dy = -2; dy <= 2; dy++) {
            for (int dx = -2; dx <= 2; dx++) {
                int pixel = pixels[(y+dy) * width + (x+dx)];
                for (int c = 0; c < 3; c++) {
                    double val = (pixel >> (c*8)) & 0xFF;
                    local_mean[c] += val;
                    local_var[c] += val * val;
                }
                count++;
            }
        }
        
        if (count > 0) {
            double total_var = 0;
            for (int c = 0; c < 3; c++) {
                local_mean[c] /= count;
                local_var[c] = local_var[c]/count - local_mean[c]*local_mean[c];
                total_var += local_var[c];
            }
            total_var /= 3.0;
            
            // Classify the sample
            if (edge > 0.4) {
                detail_sum += total_var;
            } else if (coherence > 2.0) {
                texture_sum += total_var;
            } else {
                noise_sum += total_var;
            }
            valid_samples++;
        }
    }
    
    if (valid_samples > 0) {
        *noise_level = noise_sum / valid_samples;
        *detail_level = detail_sum / valid_samples;
        *texture_level = texture_sum / valid_samples;
    } else {
        *noise_level = 0;
        *detail_level = 0;
        *texture_level = 0;
    }
}

void denoising_effect(int* pixels, int width, int height, int filter_param) {
    if (!pixels || width <= 0 || height <= 0) return;

    // Save original image for backward projection
    int* original = (int*)malloc(width * height * sizeof(int));
    if (!original) return;
    memcpy(original, pixels, width * height * sizeof(int));

    // Analyze image characteristics (for auto mode)
    double noise_level, detail_level, texture_level;
    analyze_image_characteristics(original, width, height, &noise_level, &detail_level, &texture_level);

    // Auto mode: set bilateral parameters
    double sigma_spatial = 1.5;
    double sigma_range = 18.0;
    int radius = 2;
    if (filter_param <= 0) {
        if (noise_level > detail_level * 0.7) {
            sigma_spatial = 2.2;
            sigma_range = 32.0;
            radius = 3;
        } else if (noise_level > texture_level * 0.5) {
            sigma_spatial = 1.5;
            sigma_range = 18.0;
            radius = 2;
        } else {
            sigma_spatial = 1.0;
            sigma_range = 10.0;
            radius = 1;
        }
    } else {
        // Manual mode: filter_param = 1-100, map to sigma
        double t = filter_param / 100.0;
        sigma_spatial = 1.0 + t * 2.0; // 1.0 - 3.0
        sigma_range = 10.0 + t * 40.0; // 10 - 50
        radius = (int)(sigma_spatial * 1.5 + 0.5);
        if (radius < 1) radius = 1;
        if (radius > 4) radius = 4;
    }

    int* buffer = (int*)malloc(width * height * sizeof(int));
    if (!buffer) { free(original); return; }

    double gauss_spatial[9][9];
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            gauss_spatial[dy+radius][dx+radius] = exp(-(dx*dx + dy*dy) / (2.0 * sigma_spatial * sigma_spatial));
        }
    }

    int num_iter = 3;
    for (int iter = 0; iter < num_iter; iter++) {
        // Step 1: Bilateral filter denoising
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
                buffer[y * width + x] = (nr << 16) | (ng << 8) | nb;
            }
        }
        // Step 2: Backward projection (restore structure from original)
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                int orig = original[y * width + x];
                int denoised = buffer[y * width + x];
                // Simple backward projection: keep denoised, but if difference too large, restore original
                int or_ = (orig >> 16) & 0xFF, og_ = (orig >> 8) & 0xFF, ob_ = orig & 0xFF;
                int dr_ = abs(((denoised >> 16) & 0xFF) - or_);
                int dg_ = abs(((denoised >> 8) & 0xFF) - og_);
                int db_ = abs((denoised & 0xFF) - ob_);
                int threshold = 40; // can be tuned
                if (dr_ > threshold || dg_ > threshold || db_ > threshold) {
                    buffer[y * width + x] = orig;
                }
            }
        }
        // Prepare for next iteration
        memcpy(pixels, buffer, width * height * sizeof(int));
    }
    // Copy result to output
    memcpy(pixels, buffer, width * height * sizeof(int));
    free(buffer);
    free(original);
}
