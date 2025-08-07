package bindings.java;

public class PixelEffects {
    static {
        System.loadLibrary("pixel_effects");
    }

    // Smoothing: strength 0-100
    public static native void smoothingEffect(int[] pixels, int width, int height, int channels, int strength);

    // Upscale: scale 2,4,8,16
    public static native void upscaleNxN(int[] in, int width, int height, int[] out, int scale);
}
