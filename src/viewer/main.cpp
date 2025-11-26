#include <atomic>
#include <csignal>
#include <iostream>
#include <opencv2/features2d.hpp>
#include <opencv2/opencv.hpp>
#include <sqlite3.h>
#include <vector>

std::atomic<bool> g_running(true);

void signalHandler(int signal) {
  if (signal == SIGINT || signal == SIGTERM) {
    std::cout << "\nShutting down..." << std::endl;
    g_running = false;
  }
}

struct ImageData {
  std::string image_id;
  std::vector<uint8_t> image_data;
  int width;
  int height;
  std::vector<cv::KeyPoint> keypoints;
};

class Database {
public:
  explicit Database(const std::string &db_path) : db_(nullptr) {
    int rc = sqlite3_open(db_path.c_str(), &db_);
    if (rc != SQLITE_OK) {
      throw std::runtime_error("Failed to open database: " +
                               std::string(sqlite3_errmsg(db_)));
    }
  }

  ~Database() {
    if (db_) {
      sqlite3_close(db_);
    }
  }

  Database(const Database &) = delete;
  Database &operator=(const Database &) = delete;

  ImageData getImage(int idx) {
    // Get image data
    sqlite3_stmt *stmt;
    const char *sql =
        "SELECT image_id, image_data, width, height FROM images WHERE id = ?";

    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
      throw std::runtime_error("Failed to prepare statement: " +
                               std::string(sqlite3_errmsg(db_)));
    }

    sqlite3_bind_int(stmt, 1, idx);

    ImageData data;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
      data.image_id =
          reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));

      const void *blob = sqlite3_column_blob(stmt, 1);
      int blob_size = sqlite3_column_bytes(stmt, 1);
      data.image_data.resize(blob_size);
      std::memcpy(data.image_data.data(), blob, blob_size);

      data.width = sqlite3_column_int(stmt, 2);
      data.height = sqlite3_column_int(stmt, 3);
    } else {
      sqlite3_finalize(stmt);
      throw std::runtime_error("Image with id " + std::to_string(idx) +
                               " not found");
    }
    sqlite3_finalize(stmt);

    // Get keypoints
    const char *kp_sql = "SELECT x, y, size, angle, response, octave FROM "
                         "keypoints WHERE image_id = ?";

    rc = sqlite3_prepare_v2(db_, kp_sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
      throw std::runtime_error("Failed to prepare keypoints statement: " +
                               std::string(sqlite3_errmsg(db_)));
    }

    sqlite3_bind_int(stmt, 1, idx);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
      cv::KeyPoint kp;
      kp.pt.x = sqlite3_column_double(stmt, 0);
      kp.pt.y = sqlite3_column_double(stmt, 1);
      kp.size = sqlite3_column_double(stmt, 2);
      kp.angle = sqlite3_column_double(stmt, 3);
      kp.response = sqlite3_column_double(stmt, 4);
      kp.octave = sqlite3_column_int(stmt, 5);
      data.keypoints.push_back(kp);
    }
    sqlite3_finalize(stmt);

    return data;
  }

private:
  sqlite3 *db_;
};

int main(int argc, char *argv[]) {
  if (argc != 3) {
    std::cerr << "Usage: " << argv[0] << " <database_path> <image_id>"
              << std::endl;
    std::cerr << "Example: " << argv[0] << " image_data.db 1" << std::endl;
    return 1;
  }

  std::string db_path = argv[1];
  int image_id = std::atoi(argv[2]);

  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);

  try {
    std::cout << "Opening database: " << db_path << std::endl;
    Database db(db_path);

    std::cout << "Loading image with id: " << image_id << std::endl;
    ImageData data = db.getImage(image_id);

    std::cout << "Image: " << data.image_id << std::endl;
    std::cout << "Size: " << data.width << "x" << data.height << std::endl;
    std::cout << "Keypoints: " << data.keypoints.size() << std::endl;

    // Decode image
    cv::Mat image = cv::imdecode(data.image_data, cv::IMREAD_COLOR);
    if (image.empty()) {
      throw std::runtime_error("Failed to decode image");
    }

    // Draw keypoints
    cv::Mat output;
    cv::drawKeypoints(image, data.keypoints, output, cv::Scalar(-1),
                      cv::DrawMatchesFlags::DRAW_RICH_KEYPOINTS);

    // Display
    std::string window_name =
        "SIFT Viewer - " + data.image_id + " (Press Ctrl+C to exit)";
    cv::namedWindow(window_name, cv::WINDOW_NORMAL);
    cv::imshow(window_name, output);

    std::cout << "\nDisplaying image with SIFT keypoints..." << std::endl;
    std::cout << "Press Ctrl+C to exit" << std::endl;

    // Wait for Ctrl+C
    while (g_running) {
      int key = cv::waitKey(100);
      if (key == 27 || key == 'q' || key == 'Q') { // ESC or Q key
        break;
      }
    }

    cv::destroyAllWindows();
    std::cout << "Viewer closed." << std::endl;

  } catch (const std::exception &e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
  }

  return 0;
}
