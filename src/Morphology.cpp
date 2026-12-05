//
// Created by karol on 25/11/2026.
//
#include <Morphology.h>
#include <algorithm>
#include <cstdint>

cv::Mat Morphology::dilate(const cv::Mat& input, const int kernelSize) {
    cv::Mat output(input.rows, input.cols, CV_8UC1);
    cv::Mat temp(input.rows, input.cols, CV_8UC1);
    const int halfKernel = kernelSize / 2;
    const int rows = input.rows, cols = input.cols;

    //vertical
    for (int y = 0; y < rows; ++y) {
        uint8_t* out = temp.ptr<uint8_t>(y);
        std::fill(out, out+cols, 0);
        const int y0 = std::max(0, y - halfKernel);
        const int y1 = std::min(rows - 1, y + halfKernel);
        for (int ny = y0; ny <= y1; ny++) {
            const uint8_t* in = input.ptr<uint8_t>(ny);
            for (int x = 0; x < cols; ++x) {
                out[x] = std::max(out[x], in[x]);
            }
        }
    }
    //horizontal
    for (int y = 0; y < rows; ++y) {
        const uint8_t* in =  temp.ptr<uint8_t>(y);
        uint8_t* out = output.ptr<uint8_t>(y);
        std::fill(out, out+cols, 0);
        for (int dx = -halfKernel; dx <= halfKernel; ++dx) {
            const int x_start = std::max(0, -dx);
            const int x_end = std::min(cols - 1, cols - 1 - dx);
            for (int x = x_start; x <= x_end; ++x) {
                out[x] = std::max(out[x], in[x + dx]);
            }
        }
    }
    return output;
}

cv::Mat Morphology::erode(const cv::Mat& input, const int kernelSize) {
    cv::Mat temp(input.rows, input.cols, CV_8UC1);
    cv::Mat output(input.rows, input.cols, CV_8UC1);
    const int rows = input.rows, cols = input.cols;
    const int halfKernel = kernelSize / 2;

    //vertical
    for (int y = 0; y < rows; ++y) {
        auto* out = temp.ptr<uint8_t>(y);
        std::fill(out, out+cols, 255);
        const int y0 = std::max(0, y - halfKernel);
        const int y1 = std::min(rows - 1, y + halfKernel);
        for (int ny = y0; ny <= y1; ++ny) {
            const auto* in = input.ptr<uint8_t>(ny);
            for (int x = 0; x < cols; ++x) {
                out[x] = std::min(out[x], in[x]);
            }
        }

    }
    //horizontal
    for (int y = 0; y < rows; ++y) {
        const uint8_t* in = temp.ptr<uint8_t>(y);
        uint8_t* out = output.ptr<uint8_t>(y);
        std::fill(out, out+cols, 255);
        for (int dx = -halfKernel; dx <= halfKernel; ++dx) {
            const int x_start = std::max(0, -dx);
            const int x_end = std::min(cols - 1, cols - 1 - dx);
            for (int x = x_start; x <= x_end; ++x) {
                out[x] = std::min(out[x], in[x+dx]);
            }
        }

    }
    return output;
}

cv::Mat Morphology::close(const cv::Mat& input, int kernelSize) {
    cv::Mat dilated = dilate(input, kernelSize);
    cv::Mat closed = erode(dilated, kernelSize);
    return closed;
}

cv::Mat Morphology::open(const cv::Mat& input, int kernelSize) {
    cv::Mat eroded = erode(input, kernelSize);
    cv::Mat opened = dilate(eroded, kernelSize);
    return opened;
}
