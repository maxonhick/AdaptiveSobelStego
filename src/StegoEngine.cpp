#include "StegoEngine.hpp"
#include "PayloadProtocol.hpp"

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

    size_t bits_needed = 16 * 8;
    bool found_payload = false;
    for (const auto& pixel : capacity_map) {
        uint8_t channel_val = image_data[pixel.y * width * channels + pixel.x * channels + pixel.channel];
        uint8_t actual_k = static_cast<uint8_t>(std::min<size_t>(pixel.bit_depth, bits_needed));
        reader.readBits(channel_val, actual_k);
        bits_needed -= actual_k;
        if (bits_needed == 0 && !found_payload) {
            auto payload = reader.getBytes();
            if (payload.size() < sizeof(StegoHeader)) {
                return false;
            }
        
            StegoHeader header;
            std::memcpy(&header, payload.data(), sizeof(StegoHeader));

            if (header.magic != 0x53544547) {
                return false;
            }

            uint32_t expected_header_crc = PayloadProtocol::computeCRC32(std::span<const uint8_t>(
                payload.data(), sizeof(StegoHeader) - sizeof(header.header_crc)
            ));

            if (expected_header_crc != header.header_crc) {
                return false;
            }

            found_payload = true;
            bits_needed = static_cast<size_t>(header.payload_len) * 8;
        }
        if (found_payload && bits_needed == 0) {
            break;
        }
    }

    return PayloadProtocol::unpack(reader.getBytes(), extracted_payload);
}

}