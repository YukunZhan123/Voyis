#include "message.h"
#include <cstring>
#include <stdexcept>

namespace voyis {

namespace {

template<typename T>
void writeValue(std::vector<uint8_t>& buffer, const T& value) {
    const uint8_t* data = reinterpret_cast<const uint8_t*>(&value);
    buffer.insert(buffer.end(), data, data + sizeof(T));
}

void writeString(std::vector<uint8_t>& buffer, const std::string& str) {
    if (str.size() > UINT32_MAX) {
        throw std::runtime_error("String too large for serialization");
    }
    uint32_t len = static_cast<uint32_t>(str.size());
    writeValue(buffer, len);
    buffer.insert(buffer.end(), str.begin(), str.end());
}

void writeBytes(std::vector<uint8_t>& buffer, const std::vector<uint8_t>& bytes) {
    if (bytes.size() > UINT32_MAX) {
        throw std::runtime_error("Byte array too large for serialization");
    }
    uint32_t len = static_cast<uint32_t>(bytes.size());
    writeValue(buffer, len);
    buffer.insert(buffer.end(), bytes.begin(), bytes.end());
}

template<typename T>
T readValue(const uint8_t*& data, size_t& remaining) {
    if (remaining < sizeof(T)) {
        throw std::runtime_error("Insufficient data");
    }
    T value;
    std::memcpy(&value, data, sizeof(T));
    data += sizeof(T);
    remaining -= sizeof(T);
    return value;
}

std::string readString(const uint8_t*& data, size_t& remaining) {
    uint32_t len = readValue<uint32_t>(data, remaining);
    if (remaining < len) {
        throw std::runtime_error("Insufficient data");
    }
    std::string str(reinterpret_cast<const char*>(data), len);
    data += len;
    remaining -= len;
    return str;
}

std::vector<uint8_t> readBytes(const uint8_t*& data, size_t& remaining) {
    uint32_t len = readValue<uint32_t>(data, remaining);
    if (remaining < len) {
        throw std::runtime_error("Insufficient data");
    }
    std::vector<uint8_t> bytes(data, data + len);
    data += len;
    remaining -= len;
    return bytes;
}

}

std::vector<uint8_t> ImageMessage::serialize() const {
    std::vector<uint8_t> buf;
    buf.reserve(image_data.size() + 1024);

    writeString(buf, image_id);
    writeBytes(buf, image_data);
    writeString(buf, format);
    writeValue(buf, width);
    writeValue(buf, height);
    writeValue(buf, timestamp);

    return buf;
}

ImageMessage ImageMessage::deserialize(const std::vector<uint8_t>& data) {
    const uint8_t* ptr = data.data();
    size_t remaining = data.size();

    ImageMessage msg;
    msg.image_id = readString(ptr, remaining);
    msg.image_data = readBytes(ptr, remaining);
    msg.format = readString(ptr, remaining);
    msg.width = readValue<int>(ptr, remaining);
    msg.height = readValue<int>(ptr, remaining);
    msg.timestamp = readValue<int64_t>(ptr, remaining);

    return msg;
}

std::vector<uint8_t> ProcessedImageMessage::serialize() const {
    std::vector<uint8_t> buf;
    buf.reserve(image_data.size() + keypoints.size() * 64 + 1024);

    writeString(buf, image_id);
    writeBytes(buf, image_data);
    writeString(buf, format);
    writeValue(buf, width);
    writeValue(buf, height);
    writeValue(buf, timestamp);
    writeValue(buf, processed_timestamp);

    if (keypoints.size() > UINT32_MAX) {
        throw std::runtime_error("Too many keypoints for serialization");
    }
    uint32_t nkp = static_cast<uint32_t>(keypoints.size());
    writeValue(buf, nkp);
    for (const auto& kp : keypoints) {
        writeValue(buf, kp.pt.x);
        writeValue(buf, kp.pt.y);
        writeValue(buf, kp.size);
        writeValue(buf, kp.angle);
        writeValue(buf, kp.response);
        writeValue(buf, kp.octave);
    }

    if (descriptors.size() > UINT32_MAX) {
        throw std::runtime_error("Too many descriptors for serialization");
    }
    uint32_t ndesc = static_cast<uint32_t>(descriptors.size());
    writeValue(buf, ndesc);
    for (const auto& desc : descriptors) {
        if (desc.size() > UINT32_MAX) {
            throw std::runtime_error("Descriptor too large for serialization");
        }
        uint32_t dsz = static_cast<uint32_t>(desc.size());
        writeValue(buf, dsz);
        for (float val : desc) {
            writeValue(buf, val);
        }
    }

    return buf;
}

ProcessedImageMessage ProcessedImageMessage::deserialize(const std::vector<uint8_t>& data) {
    const uint8_t* ptr = data.data();
    size_t remaining = data.size();

    ProcessedImageMessage msg;
    msg.image_id = readString(ptr, remaining);
    msg.image_data = readBytes(ptr, remaining);
    msg.format = readString(ptr, remaining);
    msg.width = readValue<int>(ptr, remaining);
    msg.height = readValue<int>(ptr, remaining);
    msg.timestamp = readValue<int64_t>(ptr, remaining);
    msg.processed_timestamp = readValue<int64_t>(ptr, remaining);

    uint32_t nkp = readValue<uint32_t>(ptr, remaining);
    msg.keypoints.reserve(nkp);
    for (uint32_t i = 0; i < nkp; ++i) {
        KeyPoint kp;
        kp.pt.x = readValue<float>(ptr, remaining);
        kp.pt.y = readValue<float>(ptr, remaining);
        kp.size = readValue<float>(ptr, remaining);
        kp.angle = readValue<float>(ptr, remaining);
        kp.response = readValue<float>(ptr, remaining);
        kp.octave = readValue<int>(ptr, remaining);
        msg.keypoints.push_back(kp);
    }

    uint32_t ndesc = readValue<uint32_t>(ptr, remaining);
    msg.descriptors.reserve(ndesc);
    for (uint32_t i = 0; i < ndesc; ++i) {
        uint32_t dsz = readValue<uint32_t>(ptr, remaining);
        std::vector<float> desc;
        desc.reserve(dsz);
        for (uint32_t j = 0; j < dsz; ++j) {
            desc.push_back(readValue<float>(ptr, remaining));
        }
        msg.descriptors.push_back(desc);
    }

    return msg;
}

} // namespace voyis
