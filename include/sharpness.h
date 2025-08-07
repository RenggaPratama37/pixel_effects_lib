#ifndef SHARPNESS_H
#define SHARPNESS_H

// Apply sharpening effect to an image
// pixels: ARGB array of pixels
// width: image width
// height: image height
// strength: sharpening strength (0-100, or <= 0 for auto)
void sharpness_effect(int* pixels, int width, int height, int strength);

#endif // SHARPNESS_H
