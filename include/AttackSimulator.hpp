#pragma once

#include <cstdint>
#include <cstddef>
#include <span>
#include <vector>

class AttackSimulator {
public:
    static std::vector<uint8_t> applyJpegCompression(
        const uint8_t* src,
        int width,
        int height,
        int channels,
        int quality
    );

    static std::vector<uint8_t> applyGaussianBlur(
        const uint8_t* src,
        int width,
        int height,
        int channels,
        int kernel_size,
        double sigma = 1.0
    );

    static std::vector<uint8_t> applyAdditiveGaussianNoise(
        const uint8_t* src,
        int width,
        int height,
        int channels,
        double mean,
        double stddev
    );

    static std::vector<uint8_t> applyLsbZeroing(
        const uint8_t* src,
        size_t total_bytes,
        uint8_t bits_to_zero
    );

    static double calculateBER(
        std::span<const uint8_t> orig_payload,
        std::span<const uint8_t> extracted_payload
    );
};