#include "PayloadProtocol.hpp"

#include <array>
#include <cstring>

namespace stego {
    
namespace {
    constexpr std::array<uint32_t, 256> GenerateCRC32Table() {
        std::array<uint32_t, 256> table{};
        for (int i = 0; i < 256; ++i) {
            uint32_t crc = i;
            for (int j = 0; j < 8; ++j) {
                if (crc & 1) {
                    crc = (crc >> 1) ^ 0xEDB88320;
                } else {
                    crc >>= 1;
                }
            }
            table[i] = crc;
        }
        return table;
    }

    constexpr std::array<uint32_t, 256> crc32_table = GenerateCRC32Table();
}

uint32_t PayloadProtocol::computeCRC32(std::span<const uint8_t> data) {
    uint32_t crc = 0xFFFFFFFF;
    for (uint8_t byte : data) {
        crc = (crc >> 8) ^ crc32_table[(crc ^ byte) & 0xFF];
    }
    return ~crc;
}

std::vector<uint8_t> PayloadProtocol::pack(std::span<const uint8_t> data) {
    StegoHeader header;
    header.magic = 0x53544547; // "STEG"
    header.payload_len = static_cast<uint32_t>(data.size());
    header.crc32 = computeCRC32(data);
    header.header_crc = computeCRC32(std::span<const uint8_t>(
        reinterpret_cast<const uint8_t*>(&header), 
        sizeof(header) - sizeof(header.header_crc))
    );

    std::vector<uint8_t> packed_data(sizeof(StegoHeader) + data.size());
    std::memcpy(packed_data.data(), &header, sizeof(StegoHeader));
    if (!data.empty()) {
        std::memcpy(packed_data.data() + sizeof(StegoHeader), data.data(), data.size());
    }

    return packed_data;
}

bool PayloadProtocol::unpack(std::span<const uint8_t> raw_bytes, std::vector<uint8_t>& extracted_data) {
    if (raw_bytes.size() < sizeof(StegoHeader)) {
        return false;
    }

    StegoHeader header;
    std::memcpy(&header, raw_bytes.data(), sizeof(StegoHeader));

    if (header.magic != 0x53544547) {
        return false;
    }

    uint32_t expected_header_crc = computeCRC32(std::span<const uint8_t>(
        raw_bytes.data(), 
        sizeof(StegoHeader) - sizeof(header.header_crc)
    ));

    if (expected_header_crc != header.header_crc) {
        return false;
    }

    if (raw_bytes.size() < sizeof(StegoHeader) + header.payload_len) {
        return false;
    }

    std::span<const uint8_t> payload_span(
        raw_bytes.data() + sizeof(StegoHeader), 
        header.payload_len
    );

    if (header.crc32 != computeCRC32(payload_span)) {
        return false;
    }

    extracted_data.assign(payload_span.begin(), payload_span.end());
    return true;
}

}