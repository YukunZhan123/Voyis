#include "ipc.h"
#include "message.h"
#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <opencv2/features2d.hpp>
#include <opencv2/opencv.hpp>
#include <thread>

std::atomic<bool> g_running(true);

void signalHandler(int signal) {
  if (signal == SIGINT || signal == SIGTERM) {
    g_running = false;
  }
}

std::vector<voyis::KeyPoint>
convertKeyPoints(const std::vector<cv::KeyPoint> &cv_keypoints) {
  std::vector<voyis::KeyPoint> keypoints;
  keypoints.reserve(cv_keypoints.size());

  for (const auto &kp : cv_keypoints) {
    voyis::KeyPoint vkp;
    vkp.pt.x = kp.pt.x;
    vkp.pt.y = kp.pt.y;
    vkp.size = kp.size;
    vkp.angle = kp.angle;
    vkp.response = kp.response;
    vkp.octave = kp.octave;
    keypoints.push_back(vkp);
  }

  return keypoints;
}

std::vector<std::vector<float>>
convertDescriptors(const cv::Mat &cv_descriptors) {
  std::vector<std::vector<float>> descriptors;

  if (cv_descriptors.empty()) {
    return descriptors;
  }

  descriptors.reserve(cv_descriptors.rows);
  for (int i = 0; i < cv_descriptors.rows; ++i) {
    std::vector<float> desc;
    desc.reserve(cv_descriptors.cols);
    for (int j = 0; j < cv_descriptors.cols; ++j) {
      desc.push_back(cv_descriptors.at<float>(i, j));
    }
    descriptors.push_back(desc);
  }

  return descriptors;
}

voyis::ProcessedImageMessage
processImage(const voyis::ImageMessage &input_msg) {
  cv::Mat image = cv::imdecode(input_msg.image_data, cv::IMREAD_GRAYSCALE);
  if (image.empty()) {
    throw std::runtime_error("Failed to decode image: " + input_msg.image_id);
  }

  cv::Ptr<cv::SIFT> sift = cv::SIFT::create();

  std::vector<cv::KeyPoint> cv_keypoints;
  cv::Mat cv_descriptors;
  sift->detectAndCompute(image, cv::noArray(), cv_keypoints, cv_descriptors);

  voyis::ProcessedImageMessage processed_msg;
  processed_msg.image_id = input_msg.image_id;
  processed_msg.image_data = input_msg.image_data;
  processed_msg.format = input_msg.format;
  processed_msg.width = image.cols;
  processed_msg.height = image.rows;
  processed_msg.timestamp = input_msg.timestamp;
  processed_msg.processed_timestamp =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now().time_since_epoch())
          .count();
  processed_msg.keypoints = convertKeyPoints(cv_keypoints);
  processed_msg.descriptors = convertDescriptors(cv_descriptors);

  return processed_msg;
}

int main(int, char **) {
  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);

  try {
    std::cout << "Feature Extractor starting..." << std::endl;

    voyis::Puller puller("tcp://localhost:5555", 1000, false);
    std::cout << "Puller connected to: tcp://localhost:5555" << std::endl;

    voyis::Pusher pusher("tcp://localhost:5556", false);
    std::cout << "Pusher connected to: tcp://localhost:5556" << std::endl;

    std::cout << "Waiting for images..." << std::endl;
    std::cout << "Press Ctrl+C to stop." << std::endl;

    size_t count = 0;
    size_t total_kp = 0;

    while (g_running) {
      std::vector<uint8_t> raw_data;

      if (!puller.pull(raw_data)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        continue;
      }

      try {
        voyis::ImageMessage img_msg =
            voyis::ImageMessage::deserialize(raw_data);

        std::cout << "\nReceived image: " << img_msg.image_id << " ("
                  << img_msg.image_data.size() / 1024.0 << " KB)" << std::endl;

        auto start = std::chrono::high_resolution_clock::now();
        voyis::ProcessedImageMessage processed_msg = processImage(img_msg);
        auto end = std::chrono::high_resolution_clock::now();

        auto duration =
            std::chrono::duration_cast<std::chrono::milliseconds>(end - start)
                .count();

        ++count;
        total_kp += processed_msg.keypoints.size();

        std::cout << "  Dimensions: " << processed_msg.width << "x"
                  << processed_msg.height << std::endl;
        std::cout << "  SIFT keypoints: " << processed_msg.keypoints.size()
                  << std::endl;
        std::cout << "  Processing time: " << duration << " ms" << std::endl;

        std::vector<uint8_t> serialized = processed_msg.serialize();
        if (pusher.push(serialized)) {
          std::cout << "  Pushed (" << serialized.size() / 1024.0 << " KB)"
                    << std::endl;
        } else {
          std::cerr << "  Failed to push" << std::endl;
        }

      } catch (const std::exception &e) {
        std::cerr << "Error processing image: " << e.what() << std::endl;
      }
    }

    std::cout << "\nShutdown complete." << std::endl;
    std::cout << "Total images processed: " << count << std::endl;
    if (count > 0) {
      std::cout << "Average keypoints: " << total_kp / count << std::endl;
    }

  } catch (const std::exception &e) {
    std::cerr << "Fatal error: " << e.what() << std::endl;
    return 1;
  }

  return 0;
}
