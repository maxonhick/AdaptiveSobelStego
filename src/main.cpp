#include <iostream>
#include <vector>
#include <string>
#include <cassert>
#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_image_write.h"
#include "BitStream.hpp"
#include "PayloadProtocol.hpp"
#include "GradientAnalyzer.hpp"
#include "StegoEngine.hpp"
#include "Metrics.hpp"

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

static std::vector<uint8_t> makeStep(int width, int height) {
    std::vector<uint8_t> image(static_cast<size_t>(width * height));
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            image[static_cast<size_t>(y * width + x)] = (x < width / 2) ? 0 : 255;
    return image;
}

static std::span<const uint8_t> asBytes(const std::string& s) {
    return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
}

void testEmbedRoundtrip() {
    const int width = 64, height = 64, channels = 1;
    auto image = makeStep(width, height);
    const uint64_t key = 0xA11CEULL;
    std::string secret = "edge";

    bool ok = stego::StegoEngine::embed(
        image.data(), width, height, channels, asBytes(secret), key);
    assert(ok);

    std::vector<uint8_t> extracted;
    bool got = stego::StegoEngine::extract(
        image.data(), width, height, channels, extracted, key);
    assert(got);
    assert(std::string(extracted.begin(), extracted.end()) == secret);
}

void testExtractRejectsWrongKey() {
    const int width = 64, height = 64, channels = 1;
    auto image = makeStep(width, height);
    const uint64_t key = 0xA11CEULL;
    std::string secret = "edge";

    assert(stego::StegoEngine::embed(
        image.data(), width, height, channels, asBytes(secret), key));

    std::vector<uint8_t> extracted;
    assert(!stego::StegoEngine::extract(
        image.data(), width, height, channels, extracted, key + 1));
}

void testEmbedRejectsOversizedPayload() {
    const int width = 64, height = 64, channels = 1;
    auto image = makeStep(width, height);
    auto original = image;
    std::string secret(300, 'x');

    bool ok = stego::StegoEngine::embed(
        image.data(), width, height, channels, asBytes(secret), 0xA11CEULL);
    assert(!ok);
    assert(image == original);
}

void testEmbedKeepsCapacityMap() {
    const int width = 64, height = 64, channels = 1;
    auto image = makeStep(width, height);
    stego::GradientAnalyzer analyzer;
    auto before = analyzer.buildCapacityMap(image.data(), width, height, channels);

    assert(stego::StegoEngine::embed(
        image.data(), width, height, channels, asBytes(std::string("edge")), 0xA11CEULL));

    auto after = analyzer.buildCapacityMap(image.data(), width, height, channels);
    assert(sameMap(before, after));
}

void testEmbedRejectsFlatField() {
    const int width = 64, height = 64, channels = 1;
    std::vector<uint8_t> image(static_cast<size_t>(width * height), 128);

    bool ok = stego::StegoEngine::embed(
        image.data(), width, height, channels, asBytes(std::string("edge")), 0xA11CEULL);
    assert(!ok);
}

void testMixedDepthTailRoundtrip() {
    const int width = 64, height = 64, channels = 1;
    std::vector<uint8_t> image(static_cast<size_t>(width * height));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t value = 0;
            if (x >= 24 && x < 40) value = 12;
            if (x >= 40) value = 255;
            image[static_cast<size_t>(y * width + x)] = value;
        }
    }

    const uint64_t key = 2;
    std::string secret = "edge";
    assert(stego::StegoEngine::embed(
        image.data(), width, height, channels, asBytes(secret), key));

    std::vector<uint8_t> extracted;
    assert(stego::StegoEngine::extract(
        image.data(), width, height, channels, extracted, key));
    assert(std::string(extracted.begin(), extracted.end()) == secret);
}

void testMetricsIdenticalImages() {
    const int width = 32, height = 32, channels = 1;
    std::vector<uint8_t> image(static_cast<size_t>(width * height), 128);

    QualityMetrics metrics = Metrics::evaluate(
        image.data(), image.data(), width, height, channels);

    assert(metrics.mse == 0.0);
    assert(std::isinf(metrics.psnr));
    assert(metrics.ssim > 0.99);
}

void testMetricsSingleBitFlip() {
    const int width = 32, height = 32;
    std::vector<uint8_t> original(static_cast<size_t>(width * height), 128);
    std::vector<uint8_t> stego = original;
    stego[0] = static_cast<uint8_t>(stego[0] ^ 1);

    double mse = Metrics::calculateMSE(original.data(), stego.data(), original.size());
    double psnr = Metrics::calculatePSNR(mse);

    assert(mse < 0.01);
    assert(psnr > 60.0);
}

void testMetricsChiSquare() {
    const int width = 32, height = 32, channels = 1;
    std::vector<uint8_t> gradient(static_cast<size_t>(width * height));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            gradient[static_cast<size_t>(y * width + x)] = static_cast<uint8_t>(x);
        }
    }

    std::mt19937_64 rng(1);
    std::uniform_int_distribution<int> bit(0, 1);
    auto randomizeLsb = [&rng, &bit](std::vector<uint8_t>& image) {
        for (uint8_t& byte : image) {
            byte = static_cast<uint8_t>((byte & 0xFE) | bit(rng));
        }
    };

    std::vector<uint8_t> noisy = gradient;
    randomizeLsb(noisy);
    double clean_chi = Metrics::chiSquareTest(gradient.data(), width, height, 0, channels);
    double noisy_chi = Metrics::chiSquareTest(noisy.data(), width, height, 0, channels);
    assert(noisy_chi > clean_chi);

    const int step_width = 64, step_height = 64;
    auto step = makeStep(step_width, step_height);
    auto stego = step;
    assert(stego::StegoEngine::embed(
        stego.data(), step_width, step_height, 1, asBytes(std::string("edge")), 660942ULL));

    auto scrambled = step;
    randomizeLsb(scrambled);
    double stego_chi = Metrics::chiSquareTest(stego.data(), step_width, step_height, 0, 1);
    double scrambled_chi = Metrics::chiSquareTest(scrambled.data(), step_width, step_height, 0, 1);
    assert(scrambled_chi < stego_chi);
}

void testEmbedRoundtripSentence() {
    const int width = 128, height = 128, channels = 1;
    auto image = makeStep(width, height);
    const uint64_t key = 660942ULL;
    std::string secret = "Hello, world. Sobel hides this note.";

    assert(stego::StegoEngine::embed(
        image.data(), width, height, channels, asBytes(secret), key));

    std::vector<uint8_t> extracted;
    assert(stego::StegoEngine::extract(
        image.data(), width, height, channels, extracted, key));
    assert(std::string(extracted.begin(), extracted.end()) == secret);
}

static void printUsage(const char* program) {
    std::cerr << "Usage:\n"
              << "  " << program << "\n"
              << "      run the built-in tests\n"
              << "  " << program << " embed <input.png> <output.png> <text...> <key>\n"
              << "      words of the text are joined by spaces; the last argument is the key\n"
              << "  " << program << " extract <input.png> <key>\n"
              << "Example:\n"
              << "  " << program << " embed input.png out.png Hello, world 660942\n"
              << "  " << program << " extract out.png 660942\n";
}

static bool parseKey(const char* text, unsigned long long& key) {
    try {
        key = std::stoull(text, nullptr, 0);
        return true;
    } catch (const std::exception&) {
        std::cerr << "ERROR: key must be an unsigned integer\n";
        return false;
    }
}

void testSequentialLsbRoundtrip() {
    const int width = 32, height = 32, channels = 1;
    std::vector<uint8_t> image(static_cast<size_t>(width * height), 128);

    std::string secret = "edge";
    assert(stego::StegoEngine::embedSequentialLsb(image.data(), width, height, channels, asBytes(secret)));
    std::vector<uint8_t> extracted;
    assert(stego::StegoEngine::extractSequentialLsb(image.data(), width, height, channels, extracted));
    assert(std::string(extracted.begin(), extracted.end()) == secret);
    image = std::vector<uint8_t>(static_cast<size_t>(width * height), 128);
    bool ok = stego::StegoEngine::embed(
        image.data(), width, height, channels, asBytes(std::string("edge")), 0xA11CEULL);
    assert(!ok);
}

void testSequentialLsbRejectsOversized() {
    const int width = 8, height = 8, channels = 1;
    std::vector<uint8_t> image(static_cast<size_t>(width * height), 128);
    std::string secret("a");
    assert(!stego::StegoEngine::embedSequentialLsb(image.data(), width, height, channels, asBytes(secret)));
}

void testSequentialLsbChannelOrder() {
    const int width = 20, height = 20, channels = 3;
    std::vector<uint8_t> image(static_cast<size_t>(width * height * channels), 128);
    std::string secret = "edge";
    assert(stego::StegoEngine::embedSequentialLsb(image.data(), width, height, channels, asBytes(secret)));
    std::vector<uint8_t> extracted;
    assert(stego::StegoEngine::extractSequentialLsb(image.data(), width, height, channels, extracted));
    assert(std::string(extracted.begin(), extracted.end()) == secret);
    auto packed = stego::PayloadProtocol::pack(asBytes(secret));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            for (int c = 0; c < channels; ++c) {
                size_t i = (y * width + x) * channels + c;
                if (i < 160) {
                    assert((image[i] & 1) == ((packed[i / 8] >> (7 - i % 8)) & 1));
                } else {
                    assert(image[static_cast<size_t>(y * width * channels + x * channels + c)] == 128);
                }
            }
        }
    }
}

void testSequentialLsbRejectsPlainImage() {
    const int width = 32, height = 32, channels = 1;
    std::vector<uint8_t> image(static_cast<size_t>(width * height), 128);
    std::vector<uint8_t> extracted;
    assert(!stego::StegoEngine::extractSequentialLsb(image.data(), width, height, channels, extracted));
}

int main(int argc, char* argv[]) {
    if (argc == 1) {
        test_payload_protocol();
        std::cout << "SUCCESS: Payload protocol test passed\n\n";
        testFlatField();
        std::cout << "SUCCESS: Flat field test passed\n";
        testStepEdge();
        std::cout << "SUCCESS: Step edge test passed\n";
        testLsDoesNotChangeMap();
        std::cout << "SUCCESS: LS does not change map test passed\n";
        testMsbRemovesStrongEdges();
        std::cout << "SUCCESS: MSB removes strong edges test passed\n";
        testMidRangeCheck();
        std::cout << "SUCCESS: Mid range check test passed\n";
        std::cout << "\n";

        testEmbedRoundtrip();
        std::cout << "SUCCESS: Embed roundtrip test passed\n";
        testExtractRejectsWrongKey();
        std::cout << "SUCCESS: Extract rejects wrong key test passed\n";
        testEmbedRejectsOversizedPayload();
        std::cout << "SUCCESS: Embed rejects oversized payload test passed\n";
        testEmbedKeepsCapacityMap();
        std::cout << "SUCCESS: Embed keeps capacity map test passed\n";
        testEmbedRejectsFlatField();
        std::cout << "SUCCESS: Embed rejects flat field test passed\n";
        testMixedDepthTailRoundtrip();
        std::cout << "SUCCESS: Mixed depth tail roundtrip test passed\n";
        testEmbedRoundtripSentence();
        std::cout << "SUCCESS: Embed roundtrip sentence test passed\n";
        std::cout << "\n";

        testMetricsIdenticalImages();
        std::cout << "SUCCESS: Identical images metrics test passed\n";
        testMetricsSingleBitFlip();
        std::cout << "SUCCESS: Single bit flip metrics test passed\n";
        testMetricsChiSquare();
        std::cout << "SUCCESS: Chi-square metrics test passed\n";
        std::cout << "\n";

        testSequentialLsbRoundtrip();
        std::cout << "SUCCESS: Sequential LSB roundtrip test passed\n";
        testSequentialLsbRejectsOversized();
        std::cout << "SUCCESS: Sequential LSB rejects oversized test passed\n";
        testSequentialLsbChannelOrder();
        std::cout << "SUCCESS: Sequential LSB channel order test passed\n";
        testSequentialLsbRejectsPlainImage();
        std::cout << "SUCCESS: Sequential LSB rejects plain image test passed\n";
        std::cout << "\n";

        std::cout << "SUCCESS: All tests passed\n";
        return 0;
    }

    std::string command = argv[1];
    if (command == "extract" && argc == 4) {
        unsigned long long key = 0;
        if (!parseKey(argv[3], key)) {
            printUsage(argv[0]);
            return 1;
        }

        int width = 0;
        int height = 0;
        int file_channels = 0;
        const int channels = 3;
        unsigned char* image_data = stbi_load(argv[2], &width, &height, &file_channels, channels);
        if (image_data == nullptr) {
            std::cerr << "ERROR: Failed to load image\n";
            return 1;
        }

        std::vector<uint8_t> extracted;
        bool ok = stego::StegoEngine::extract(image_data, width, height, channels, extracted, key);
        stbi_image_free(image_data);

        if (!ok) {
            std::cerr << "ERROR: Failed to extract payload\n";
            return 1;
        }
        std::cout << std::string(extracted.begin(), extracted.end()) << "\n";
        return 0;
    }

    if (command == "embed" && argc >= 6) {
        unsigned long long key = 0;
        if (!parseKey(argv[argc - 1], key)) {
            printUsage(argv[0]);
            return 1;
        }

        std::string text = argv[4];
        for (int i = 5; i < argc - 1; ++i) {
            text.push_back(' ');
            text += argv[i];
        }

        int width = 0;
        int height = 0;
        int file_channels = 0;
        unsigned char* image_data = stbi_load(argv[2], &width, &height, &file_channels, 3);
        if (image_data == nullptr) {
            std::cerr << "ERROR: Failed to load image\n";
            return 1;
        }

        bool ok = stego::StegoEngine::embed(image_data, width, height, 3, asBytes(text), key);
        if (!ok) {
            std::cerr << "ERROR: Failed to embed payload\n";
            stbi_image_free(image_data);
            return 1;
        }
        if (!stbi_write_png(argv[3], width, height, 3, image_data, width * 3)) {
            std::cerr << "ERROR: Failed to save image\n";
            std::cerr << "[" << argv[3] << "] " << stbi_failure_reason() << "\n";
            stbi_image_free(image_data);
            return 1;
        }
        stbi_image_free(image_data);
        return 0;
    }

    std::cerr << "ERROR: Invalid command\n";
    printUsage(argv[0]);
    return 1;
}