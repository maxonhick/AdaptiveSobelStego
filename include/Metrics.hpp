#pragma once

#include <cstdint>
#include <cstddef>
#include <span>
#include <vector>

struct QualityMetrics {
    double mse;
    double psnr;
    double ssim;
};

class Metrics {
public:
    static QualityMetrics evaluate(
        const uint8_t* original,
        const uint8_t* stego,
        int width,
        int height,
        int channels
    );

    static double calculateMSE(
        const uint8_t* original,
        const uint8_t* stego,
        size_t total_bytes
    );

    static double calculatePSNR(double mse, double max_val = 255.0);

    static double calculateSSIM(
        const uint8_t* original,
        const uint8_t* stego,
        int width,
        int height,
        int channels
    );

    static double chiSquareTest(
        const uint8_t* image_data,
        int width,
        int height,
        int channel,
        int channels
    );
};