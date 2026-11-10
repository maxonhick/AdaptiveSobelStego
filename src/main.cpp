#include <iostream>
#include <vector>
#include <string>
#include <cassert>

#include "BitStream.hpp"
#include "PayloadProtocol.hpp"

int main() {
    std::string secret = "Sobel Stego Test Payload AND BitStream 2026!";
    std::span<const uint8_t> payload_span(
        reinterpret_cast<const uint8_t*>(secret.data()), 
        secret.size()
    );

    std::vector<uint8_t> packed = stego::PayloadProtocol::pack(payload_span);

    std::vector<uint8_t> mock_pixels(2000, 128);

    stego::BitWriter writer(packed);
    size_t pixel_idx = 0;
    std::vector<uint8_t> k_steps;

    while (writer.hasMoreBits() && pixel_idx < mock_pixels.size()) {
        uint8_t nominal_k = (pixel_idx % 2 == 0) ? 1 : 2;
        
        size_t rem = writer.bitsRemaining();
        uint8_t actual_k = static_cast<uint8_t>(std::min<size_t>(nominal_k, rem));

        mock_pixels[pixel_idx] = writer.writeBits(mock_pixels[pixel_idx], nominal_k);
        k_steps.push_back(actual_k);
        ++pixel_idx;
    }

    std::cout << "DEBUG: pixel_idx = " << pixel_idx << " / " << mock_pixels.size() << "\n";
    std::cout << "DEBUG: bitsRemaining = " << writer.bitsRemaining() << "\n";
    std::cout << "DEBUG: packed size bytes = " << packed.size() << "\n";
    assert(!writer.hasMoreBits() && "Все биты должны быть записаны");

    stego::BitReader reader;
    for (size_t i = 0; i < k_steps.size(); ++i) {
        reader.readBits(mock_pixels[i], k_steps[i]);
    }

    std::vector<uint8_t> extracted;
    bool unpack_ok = stego::PayloadProtocol::unpack(reader.getBytes(), extracted);

    assert(unpack_ok && "Пакет должен успешно распаковаться и пройти CRC32");
    std::string result(extracted.begin(), extracted.end());
    assert(result == secret && "Извлечённые данные должны совпадать с исходными");

    std::cout << "SUCCESS: Roundtrip test passed. Extracted message: " << result << "\n";
    return 0;
}