#include "Metrics.hpp"

#include <cmath>
#include <limits>

namespace {

double brightness(int x, int y, int width, int channels, const uint8_t* image) {
    size_t pixel = static_cast<size_t>(y * width + x);
    if (channels == 1) {
        return image[pixel];
    }
    double sum = 0.0;
    for (int i = 0; i < channels; ++i) {
        sum += image[pixel * static_cast<size_t>(channels) + static_cast<size_t>(i)];
    }
    return sum / channels;
}

}  // namespace

double Metrics::calculateMSE(
    const uint8_t* original,
    const uint8_t* stego,
    size_t total_bytes
) {
    double mse = 0.0;
    for (size_t i = 0; i < total_bytes; i++) {
        mse += (original[i] - stego[i]) * (original[i] - stego[i]);
    }
    return mse / total_bytes;
}

double Metrics::calculatePSNR(double mse, double max_val) {
    if (mse == 0.0) return std::numeric_limits<double>::infinity();
    return 10 * log10(max_val * max_val / mse);
}

double Metrics::calculateSSIM(
    const uint8_t* original,
    const uint8_t* stego,
    int width,
    int height,
    int channels
) {
    if (width < 8 || height < 8) {
        return 1.0;
    }

    const int windows_x = width - 7;
    const int windows_y = height - 7;
    const double c1 = (0.01 * 255.0) * (0.01 * 255.0);
    const double c2 = (0.03 * 255.0) * (0.03 * 255.0);
    double ssim = 0.0;

    for (int y = 0; y < windows_y; ++y) {
        for (int x = 0; x < windows_x; ++x) {
            double mu_x = 0.0;
            double mu_y = 0.0;
            for (int dy = 0; dy < 8; ++dy) {
                for (int dx = 0; dx < 8; ++dx) {
                    mu_x += brightness(x + dx, y + dy, width, channels, original);
                    mu_y += brightness(x + dx, y + dy, width, channels, stego);
                }
            }
            mu_x /= 64.0;
            mu_y /= 64.0;

            double sigma_x = 0.0;
            double sigma_y = 0.0;
            double sigma_xy = 0.0;
            for (int dy = 0; dy < 8; ++dy) {
                for (int dx = 0; dx < 8; ++dx) {
                    double dx_value = brightness(x + dx, y + dy, width, channels, original) - mu_x;
                    double dy_value = brightness(x + dx, y + dy, width, channels, stego) - mu_y;
                    sigma_x += dx_value * dx_value;
                    sigma_y += dy_value * dy_value;
                    sigma_xy += dx_value * dy_value;
                }
            }
            sigma_x /= 64.0;
            sigma_y /= 64.0;
            sigma_xy /= 64.0;

            ssim += (2.0 * mu_x * mu_y + c1) * (2.0 * sigma_xy + c2)
                / ((mu_x * mu_x + mu_y * mu_y + c1) * (sigma_x + sigma_y + c2));
        }
    }
    return ssim / (static_cast<double>(windows_x) * static_cast<double>(windows_y));
}

QualityMetrics Metrics::evaluate(
    const uint8_t* original,
    const uint8_t* stego,
    int width,
    int height,
    int channels
) {
    return QualityMetrics(
        calculateMSE(original, stego, width * height * channels), 
        calculatePSNR(
            calculateMSE(original, stego, width * height * channels), 
            255
        ), 
        calculateSSIM(original, stego, width, height, channels)
    );
}

double Metrics::chiSquareTest(
    const uint8_t* image_data,
    int width,
    int height,
    int channel,
    int channels
) {
   int * histogram = new int[256];
   for (int i = 0; i < 256; i++) {
    histogram[i] = 0;
   }
   for (int y = 0; y < height; y++) {
    for (int x = 0; x < width; x++) {
        histogram[image_data[(y * width + x) * channels + channel]]++;
    }
   }
   double chiSquare = 0.0;
   for (int i = 0; i < 128; i++) {
    double expected = (histogram[2 * i] + histogram[2 * i + 1]) / 2.0;
    if (expected > 0)
        chiSquare += (histogram[2 * i] - expected) * (histogram[2 * i] - expected) / expected;
   }
   delete[] histogram;
   return chiSquare;
}
