#pragma once
#include "GradientAnalyzer.hpp"
#include "PayloadProtocol.hpp"
#include "BitStream.hpp"
#include <string>
#include <algorithm>
#include <random>

namespace stego {

class StegoEngine {
public:
    // Embedding: modifies image_data in-place
    static bool embed(
        uint8_t* image_data, 
        int width, int height, int channels,
        std::span<const uint8_t> payload, 
        uint64_t secret_key,
        const Thresholds& thresholds = {}
    );

    // Extraction: returns the payload
    static bool extract(
        const uint8_t* image_data, 
        int width, int height, int channels,
        std::vector<uint8_t>& extracted_payload, 
        uint64_t secret_key,
        const Thresholds& thresholds = {}
    );

    static bool embedSequentialLsb(
    uint8_t* image_data,
    int width, int height, int channels,
    std::span<const uint8_t> payload);

    static bool extractSequentialLsb(
        const uint8_t* image_data,
        int width, int height, int channels,
        std::vector<uint8_t>& extracted_payload);
};

}
