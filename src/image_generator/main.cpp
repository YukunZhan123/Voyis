#include "ipc.h"
#include "message.h"
#include <atomic>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

std::atomic<bool> g_running(true);

void signalHandler(int signal) {
  if (signal == SIGINT || signal == SIGTERM) {
    g_running = false;
  }
}

std::vector<uint8_t> readFile(const std::string &filepath) {
  std::ifstream file(filepath, std::ios::binary | std::ios::ate);
  if (!file) {
    throw std::runtime_error("Failed to open file: " + filepath);
  }

  std::streamsize size = file.tellg();
  file.seekg(0, std::ios::beg);

  std::vector<uint8_t> buffer(size);
  if (!file.read(reinterpret_cast<char *>(buffer.data()), size)) {
    throw std::runtime_error("Failed to read file: " + filepath);
  }

  return buffer;
}

std::string getFileExtension(const std::string &filepath) {
  fs::path p(filepath);
  std::string ext = p.extension().string();
  if (!ext.empty() && ext[0] == '.') {
    ext = ext.substr(1);
  }
  for (char &c : ext) {
    c = std::tolower(c);
  }
  return ext;
}

bool isImageFile(const std::string &filepath) {
  std::string ext = getFileExtension(filepath);
  return ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "bmp" ||
         ext == "tiff" || ext == "tif";
}

std::vector<std::string> collectImageFiles(const std::string &directory) {
  std::vector<std::string> files;

  if (!fs::exists(directory)) {
    throw std::runtime_error("Directory not exist: " + directory);
  }

  if (!fs::is_directory(directory)) {
    throw std::runtime_error("Wrong path: " + directory);
  }

  for (const auto &entry : fs::directory_iterator(directory)) {
    if (entry.is_regular_file() && isImageFile(entry.path().string())) {
      files.push_back(entry.path().string());
    }
  }

  std::sort(files.begin(), files.end());
  return files;
}

int main(int argc, char *argv[]) {
  if (argc != 2) {
    std::cerr << "Usage: " << argv[0] << " <image_directory>" << std::endl;
    return 1;
  }

  std::string image_dir = argv[1];

  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);

  try {
    std::cout << "Image directory: " << image_dir << std::endl;

    std::vector<std::string> image_files = collectImageFiles(image_dir);
    if (image_files.empty()) {
      std::cerr << "No image files found: " << image_dir << std::endl;
      return 1;
    }

    std::cout << "Found " << image_files.size() << " image file(s)"
              << std::endl;

    voyis::Pusher pusher("tcp://*:5555");
    std::cout << "Press Ctrl+C to stop." << std::endl;

    size_t count = 0;
    size_t total_bytes = 0;

    while (g_running) {
      for (size_t i = 0; i < image_files.size() && g_running; ++i) {
        const std::string &filepath = image_files[i];

        try {
          std::vector<uint8_t> image_data = readFile(filepath);
          total_bytes += image_data.size();

          voyis::ImageMessage msg;
          msg.image_id = fs::path(filepath).filename().string() + "_" +
                         std::to_string(count);
          msg.image_data = std::move(image_data);
          msg.format = getFileExtension(filepath);
          msg.width = 0;
          msg.height = 0;
          msg.timestamp =
              std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::system_clock::now().time_since_epoch())
                  .count();

          std::vector<uint8_t> serialized = msg.serialize();
          if (pusher.push(serialized)) {
            ++count;
            std::cout << "[" << count << "] Pushed: " << filepath << " ("
                      << msg.image_data.size() / 1024.0 << " KB)" << std::endl;
          } else {
            std::cerr << "Failed to push image: " << filepath << std::endl;
          }

          std::this_thread::sleep_for(std::chrono::milliseconds(200));

        } catch (const std::exception &e) {
          std::cerr << "Error processing image " << filepath << ": " << e.what()
                    << std::endl;
        }
      }
    }

    std::cout << "Total images pushed: " << count << std::endl;
    std::cout << "Total data sent: " << total_bytes / (1024.0 * 1024.0) << " MB"
              << std::endl;

  } catch (const std::exception &e) {
    std::cerr << "Fatal error: " << e.what() << std::endl;
    return 1;
  }

  return 0;
}
