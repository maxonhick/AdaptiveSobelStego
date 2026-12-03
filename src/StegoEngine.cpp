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

    size_t target = 16 * 8;
    size_t got = 0;
    bool parsed = false;

    for (const auto& pixel : capacity_map) {
        uint8_t actual_k = pixel.bit_depth;
        if (parsed) {
            actual_k = static_cast<uint8_t>(std::min<size_t>(pixel.bit_depth, target - got));
        }

        size_t index = (static_cast<size_t>(pixel.y) * width + pixel.x) * channels + pixel.channel;
        reader.readBits(image_data[index], actual_k);
        got += actual_k;

        if (!parsed && got >= 16 * 8) {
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

            if (!parsed && got >= 16 * 8) {
                parsed = true;
                target = 16 * 8 + static_cast<size_t>(header.payload_len) * 8;
            }
        }
        if (parsed && got >= target) break;
    }

    return PayloadProtocol::unpack(reader.getBytes(), extracted_payload);
}

bool StegoEngine::embedSequentialLsb(
    uint8_t* image_data,
    int width, int height, int channels,
    std::span<const uint8_t> payload
) {
    auto packed = PayloadProtocol::pack(payload);
    if (packed.size() * 8 > width * height * channels) {
        return false;
    }
    
    auto writer = BitWriter(packed);
    size_t index = 0;
    for (int y = 0; y < height; y++) {
        if (!writer.hasMoreBits()) break;

        for (int x = 0; x < width; x++) {
            if (!writer.hasMoreBits()) break;

            for (int c = 0; c < channels; c++) {
                if (!writer.hasMoreBits()) break;
                index = (y * width + x) * channels + c;
                image_data[index] = writer.writeBits(image_data[index], 1);
            }
        }
    }

    return !writer.hasMoreBits();
}

bool StegoEngine::extractSequentialLsb(
    const uint8_t* image_data,
    int width, int height, int channels,
    std::vector<uint8_t>& extracted_payload
) {
    BitReader reader;
    size_t index = 0;
    size_t got = 0;
    size_t target = 16 * 8;
    bool parsed = false;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            for (int c = 0; c < channels; c++) {
                index = (y * width + x) * channels + c;
                reader.readBits(image_data[index], 1);
                got++;
                if (!parsed && got >= 16 * 8) {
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
                    
                    parsed = true;
                    target = 16 * 8 + static_cast<size_t>(header.payload_len) * 8;
                }
                if (parsed && got >= target) break;
            }
            if (parsed && got >= target) break;
        }
        if (parsed && got >= target) break;
    }

    return PayloadProtocol::unpack(reader.getBytes(), extracted_payload);
}

}