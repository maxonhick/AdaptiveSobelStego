#include <algorithm>
#include <stdexcept>

#include "BitStream.hpp"

namespace stego {

BitWriter::BitWriter(std::span<const uint8_t> data)
    : data_(data), byte_pos_(0), bit_pos_(0) {}

bool BitWriter::hasMoreBits() const {
    return bitsRemaining() > 0;
}

size_t BitWriter::bitsRemaining() const {
    const size_t total_bits = data_.size() * 8;
    const size_t consumed_bits = byte_pos_ * 8 + bit_pos_;
    return (consumed_bits >= total_bits) ? 0 : (total_bits - consumed_bits);
}

uint8_t BitWriter::writeBits(uint8_t channel_val, uint8_t k) {
    if (k == 0 || k > 8) {
        throw std::invalid_argument("k must be between 1 and 8");
    }
    if (!hasMoreBits()) {
        throw std::runtime_error("No more bits to write");
    }

    uint8_t bits_to_write = static_cast<uint8_t>(std::min<size_t>(k, bitsRemaining()));
    uint8_t extracted_bits = 0;

    for (uint8_t i = 0; i < bits_to_write; ++i) {
        uint8_t bit = static_cast<uint8_t>((data_[byte_pos_] >> (7 - bit_pos_)) & 1);
        extracted_bits = static_cast<uint8_t>((extracted_bits << 1) | bit);

        ++bit_pos_;
        if (bit_pos_ == 8) {
            bit_pos_ = 0;
            ++byte_pos_;
        }
    }

    uint8_t mask = static_cast<uint8_t>((1 << bits_to_write) - 1);
    return static_cast<uint8_t>((channel_val & ~mask) | (extracted_bits & mask));
}


void BitReader::readBits(uint8_t channel_val, uint8_t k) {
    if (k == 0 || k > 8) {
        return;
    }

    uint8_t extracted = static_cast<uint8_t>(channel_val & ((1 << k) - 1));

    for (int i = static_cast<int>(k) - 1; i >= 0; --i) {
        uint8_t bit = static_cast<uint8_t>((extracted >> i) & 1);
        current_byte_ = static_cast<uint8_t>((current_byte_ << 1) | bit);
        ++bit_count_;
        ++total_bits_;

        if (bit_count_ == 8) {
            buffer_.push_back(current_byte_);
            current_byte_ = 0;
            bit_count_ = 0;
        }
    }
}

const std::vector<uint8_t>& BitReader::getBytes() const {
    return buffer_;
}

size_t BitReader::totalBitsRead() const {
    return total_bits_;
}

}