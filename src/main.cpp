#include <iostream>
#include <vector>
#include <string>
#include <cassert>
#include <algorithm>

#include "BitStream.hpp"
#include "PayloadProtocol.hpp"
#include "GradientAnalyzer.hpp"

void test_payload_protocol() {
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
}

static size_t countDepth(const std::vector<stego::PixelCapacity>& map, uint8_t depth) {
    return std::count_if(map.begin(), map.end(), [depth](const stego::PixelCapacity& p) {
        return p.bit_depth == depth;
    });
}
static bool sameMap(const std::vector<stego::PixelCapacity>& a, const std::vector<stego::PixelCapacity>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].x != b[i].x || a[i].y != b[i].y ||
            a[i].channel != b[i].channel || a[i].bit_depth != b[i].bit_depth) {
            return false;
        }
    }
    return true;
}

void testFlatField() {
    const int width = 32, height = 32, channels = 1;
    std::vector<uint8_t> image(width * height, 128);

    stego::GradientAnalyzer analyzer;
    auto map = analyzer.buildCapacityMap(image.data(), width, height, channels);

    assert(map.empty());
    assert(analyzer.calculateMaxPayloadBytes(map) == 0);
}

void testStepEdge() {
    const int width = 32, height = 32, channels = 1;
    std::vector<uint8_t> image(width * height);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            image[y * width + x] = (x < width / 2) ? 0 : 255;

    stego::GradientAnalyzer analyzer;
    auto map = analyzer.buildCapacityMap(image.data(), width, height, channels);

    assert(!map.empty());
    assert(stego::GradientAnalyzer::calculateMaxPayloadBytes(map) > 0);

    for (const auto& p : map) {
        assert(p.bit_depth == 2);
        assert(p.x == 15 || p.x == 16);
        assert(p.y >= 1 && p.y <= 30);
        assert(p.channel == 0);
    }

    assert(map.size() == 30 * 2);

    assert(map.front().y == 1 && map.front().x == 15);
    assert(map[1].y == 1 && map[1].x == 16);
}

void testLsDoesNotChangeMap() {
    const int width = 32, height = 32, channels = 1;
    std::vector<uint8_t> image(width * height);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            image[y * width + x] = (x < width / 2) ? 0 : 255;
    
    auto corrupted_image = image;
    for (auto& pixel : corrupted_image) 
        pixel = static_cast<uint8_t>(pixel ^ 0x3);

    stego::GradientAnalyzer analyzer;
    auto map = analyzer.buildCapacityMap(image.data(), width, height, channels);
    auto corrupted_map = analyzer.buildCapacityMap(corrupted_image.data(), width, height, channels);

    assert(sameMap(map, corrupted_map));
}

void testMsbRemovesStrongEdges() {
    const int width = 32, height = 32, channels = 1;
    std::vector<uint8_t> image(width * height);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            image[y * width + x] = (x < width / 2) ? 0 : 255;

    auto flat = image;
    std::fill(flat.begin(), flat.end(), static_cast<uint8_t>(128));

    stego::GradientAnalyzer analyzer;
    auto map = analyzer.buildCapacityMap(image.data(), width, height, channels);
    auto flat_map = analyzer.buildCapacityMap(flat.data(), width, height, channels);

    assert(countDepth(map, 2) > countDepth(flat_map, 2));
    assert(flat_map.empty());
}

void testMidRangeCheck() {
    const int width = 32, height = 32, channels = 1;
    std::vector<uint8_t> image(width * height);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            image[y * width + x] = (x < width / 2) ? 0 : 12;
    
    stego::GradientAnalyzer analyzer;
    auto map = analyzer.buildCapacityMap(image.data(), width, height, channels);

    assert(map.size() != 0);
    assert(countDepth(map, 1) > 0);
}

int main() {
    test_payload_protocol();
    testFlatField();
    testStepEdge();
    testLsDoesNotChangeMap();
    testMsbRemovesStrongEdges();
    testMidRangeCheck();
    return 0;
}