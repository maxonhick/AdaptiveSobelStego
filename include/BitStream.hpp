#pragma once
#include <cstdint>
#include <vector>
#include <span>
#include <stdexcept>

namespace stego {
class BitWriter {
public:
    explicit BitWriter(std::span<const uint8_t> data);

    // Write k bits from the data stream into the lower-order bits of the channel_val byte.
    uint8_t writeBits(uint8_t channel_val, uint8_t k);
    
    [[nodiscard]] bool hasMoreBits() const;
    [[nodiscard]] size_t bitsRemaining() const;

private:
    std::span<const uint8_t> data_;
    size_t byte_pos_ = 0;
    uint8_t bit_pos_ = 0;
};

class BitReader {
public:
    // Read k bits from the lower-order bits of the channel_val byte and accumulate in the buffer
    void readBits(uint8_t channel_val, uint8_t k);
    
    [[nodiscard]] const std::vector<uint8_t>& getBytes() const;
    [[nodiscard]] size_t totalBitsRead() const;

private:
    std::vector<uint8_t> buffer_;
    uint8_t current_byte_ = 0;
    uint8_t bit_count_ = 0;
    size_t total_bits_ = 0;
};

}