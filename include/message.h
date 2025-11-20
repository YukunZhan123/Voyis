#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <memory>

namespace voyis {

struct Point2f {
    float x;
    float y;

    Point2f() : x(0.0f), y(0.0f) {}
    Point2f(float x_, float y_) : x(x_), y(y_) {}
};

struct KeyPoint {
    Point2f pt;
    float size;
    float angle;
    float response;
    int octave;

    KeyPoint() : size(0), angle(-1), response(0), octave(0) {}
};

struct ImageMessage {
    std::string image_id;
    std::vector<uint8_t> image_data;
    std::string format;
    int width;
    int height;
    int64_t timestamp;

    ImageMessage() : width(0), height(0), timestamp(0) {}

    std::vector<uint8_t> serialize() const;
    static ImageMessage deserialize(const std::vector<uint8_t>& data);
};

struct ProcessedImageMessage {
    std::string image_id;
    std::vector<uint8_t> image_data;
    std::string format;
    int width;
    int height;
    int64_t timestamp;
    int64_t processed_timestamp;
    std::vector<KeyPoint> keypoints;
    std::vector<std::vector<float>> descriptors;

    ProcessedImageMessage() : width(0), height(0), timestamp(0), processed_timestamp(0) {}

    std::vector<uint8_t> serialize() const;
    static ProcessedImageMessage deserialize(const std::vector<uint8_t>& data);
};

}
