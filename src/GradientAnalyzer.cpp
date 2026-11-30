#include "GradientAnalyzer.hpp"

#include <cmath>
#include <stdexcept>

namespace stego {

GradientAnalyzer::GradientAnalyzer(Thresholds thresholds)
    : thresholds_(thresholds) {}

std::vector<PixelCapacity> GradientAnalyzer::buildCapacityMap(
    const uint8_t* image_data, 
    int width, 
    int height, 
    int channels
) {
    std::vector<PixelCapacity> capacity_map;
    capacity_map.reserve(width * height);

    for (int y = 1; y < height - 1; ++y) {
        for (int x = 1; x < width - 1; ++x) {
            for (int ch = 0; ch < channels; ++ch) {
                float gradient = computeMSBSobelGradient(image_data, x, y, ch, width, channels);
                int bit_depth = 0;
                if (gradient < thresholds_.t1) {
                    bit_depth = 0;
                } else if (gradient < thresholds_.t2) {
                    bit_depth = 1;
                } else {
                    bit_depth = 2;
                }
                if (bit_depth > 0) {
                    capacity_map.push_back({
                        static_cast<uint32_t>(x), 
                        static_cast<uint32_t>(y), 
                        static_cast<uint8_t>(ch), 
                        static_cast<uint8_t>(bit_depth)
                    });
                }
            }
        }
    }

    return capacity_map;
}

size_t GradientAnalyzer::calculateMaxPayloadBytes(const std::vector<PixelCapacity>& map) {
    size_t total_capacity = 0;
    for (const auto& pixel : map) 
        total_capacity += pixel.bit_depth;
    return total_capacity / 8;
}

float GradientAnalyzer::computeMSBSobelGradient(
    const uint8_t* data, 
    int x, int y, int ch, 
    int width, int step
) {
    int Gx[3][3] = {
        {-1, 0, 1},
        {-2, 0, 2},
        {-1, 0, 1}
    };
    int Gy[3][3] = {
        {-1, -2, -1},
        {0, 0, 0},
        {1, 2, 1}
    };
    int sum_Gx = 0;
    int sum_Gy = 0;
    for (int i = -1; i <= 1; ++i) {
        for (int j = -1; j <= 1; ++j) {
            uint8_t pixel = data[((y + i) * width + (x + j)) * step + ch] & 0xFC;
            sum_Gx += pixel * Gx[i + 1][j + 1];
            sum_Gy += pixel * Gy[i + 1][j + 1];
        }
    }

    return std::sqrt(sum_Gx * sum_Gx + sum_Gy * sum_Gy);
}

}