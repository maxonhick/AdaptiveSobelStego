#pragma once
#include <cstdint>
#include <vector>
#include <span>

namespace stego {

#pragma pack(push, 1)
struct StegoHeader {
    uint32_t magic;      // 0x53544547 ("STEG") — a sign of the presence of a container
    uint32_t payload_len;// Size of the payload in bytes
    uint32_t crc32;      // CRC32 checksum of the payload
    uint32_t header_crc; // CRC32 of the first 12 bytes of the header
};
#pragma pack(pop)

class PayloadProtocol {
public:
    static std::vector<uint8_t> pack(std::span<const uint8_t> data);

    static bool unpack(std::span<const uint8_t> raw_bytes, std::vector<uint8_t>& extracted_data);

    static uint32_t computeCRC32(std::span<const uint8_t> data);
};

}