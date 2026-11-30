#pragma once
#include <cstdint>
#include <vector>

namespace stego {
struct PixelCapacity {
    uint32_t x;
    uint32_t y;
    uint8_t channel;   // 0 (B), 1 (G), 2 (R)
    uint8_t bit_depth; // 0 (skip), 1, or 2 bits
};

struct Thresholds {
    float t1 = 30.0f;  // Threshold of weak texture (1 bit)
    float t2 = 80.0f;  // Threshold of a pronounced edge (2 bits)
};

class GradientAnalyzer {
public:
    explicit GradientAnalyzer(Thresholds thresholds = {});

    // Building a capacity map based on a raw image (BGR, continuous buffer)
    std::vector<PixelCapacity> buildCapacityMap(
        const uint8_t* image_data, 
        int width, 
        int height, 
        int channels
    );

    // Calculation of the maximum capacity in bytes
    static size_t calculateMaxPayloadBytes(const std::vector<PixelCapacity>& map);

private:
    Thresholds thresholds_;

    // Calculation of the Sobel gradient magnitude using the most significant 6 bits of the pixels.
    float computeMSBSobelGradient(
        const uint8_t* data, 
        int x, int y, int ch, 
        int width, int step
    );
};

}
