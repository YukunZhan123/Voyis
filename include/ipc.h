#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace voyis {

class Pusher {
public:
  explicit Pusher(const std::string &endpoint, bool bind = true);
  ~Pusher();

  Pusher(const Pusher &) = delete;
  Pusher &operator=(const Pusher &) = delete;

  bool push(const std::vector<uint8_t> &data);
  bool connectTo(const std::string &endpoint);
  bool isConnected() const { return connected_; }

private:
  void *context_;
  void *socket_;
  std::string endpoint_;
  std::atomic<bool> connected_;
};

class Puller {
public:
  explicit Puller(const std::string &endpoint, int timeout_ms = 1000,
                  bool bind = false);
  ~Puller();

  Puller(const Puller &) = delete;
  Puller &operator=(const Puller &) = delete;

  bool pull(std::vector<uint8_t> &data);
  void setTimeout(int timeout_ms);
  bool connectTo(const std::string &endpoint);
  bool isConnected() const { return connected_; }

private:
  void *context_;
  void *socket_;
  std::string endpoint_;
  int timeout_ms_;
  std::atomic<bool> connected_;
};

} // namespace voyis
