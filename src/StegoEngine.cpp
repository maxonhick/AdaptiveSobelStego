#include "StegoEngine.hpp"

namespace stego {

bool StegoEngine::embed(
    uint8_t* image_data, 
    int width, int height, int channels,
    std::span<const uint8_t> payload, 
    uint64_t secret_key,
    const Thresholds& thresholds
) {
    GradientAnalyzer analyzer(thresholds);

    auto capacity_map = analyzer.buildCapacityMap(image_data, width, height, channels);
    auto packed = PayloadProtocol::pack(payload);

    size_t sum_bits = 0;
    for (const auto& pixel : capacity_map) {
        sum_bits += pixel.bit_depth;
    }

    if (sum_bits < packed.size() * 8) {
        return false;
    }

    std::mt19937_64 rng(secret_key);
    std::shuffle(capacity_map.begin(), capacity_map.end(), rng);

    BitWriter writer(packed);

    for (const auto& pixel : capacity_map) {
        if (!writer.hasMoreBits()) break;

        size_t index = (static_cast<size_t>(pixel.y) * width + pixel.x) * channels + pixel.channel;
        image_data[index] = writer.writeBits(image_data[index], pixel.bit_depth);
    }

    return true;
}

bool StegoEngine::extract(
    const uint8_t* image_data, 
    int width, int height, int channels,
    std::vector<uint8_t>& extracted_payload, 
    uint64_t secret_key,
    const Thresholds& thresholds
) {
    GradientAnalyzer analyzer(thresholds);

    auto capacity_map = analyzer.buildCapacityMap(image_data, width, height, channels);

    std::mt19937_64 rng(secret_key);
    std::shuffle(capacity_map.begin(), capacity_map.end(), rng);

    BitReader reader;

    for (const auto& pixel : capacity_map) {
        uint8_t channel_val = image_data[pixel.y * width * channels + pixel.x * channels + pixel.channel];
        reader.readBits(channel_val, pixel.bit_depth);
    }

    return PayloadProtocol::unpack(reader.getBytes(), extracted_payload);
}

}