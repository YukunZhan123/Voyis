#include "ipc.h"
#include <chrono>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <zmq.h>

namespace voyis {

Pusher::Pusher(const std::string &endpoint, bool bind)
    : context_(nullptr), socket_(nullptr), endpoint_(endpoint),
      connected_(false) {

  context_ = zmq_ctx_new();
  if (!context_) {
    throw std::runtime_error("Failed to create ZeroMQ context");
  }

  socket_ = zmq_socket(context_, ZMQ_PUSH);
  if (!socket_) {
    zmq_ctx_destroy(context_);
    throw std::runtime_error("Failed to create ZeroMQ PUSH socket");
  }

  int linger = 0;
  if (zmq_setsockopt(socket_, ZMQ_LINGER, &linger, sizeof(linger)) != 0) {
    zmq_close(socket_);
    zmq_ctx_destroy(context_);
    throw std::runtime_error("Failed to set linger option");
  }

  int sndhwm = 1000;
  if (zmq_setsockopt(socket_, ZMQ_SNDHWM, &sndhwm, sizeof(sndhwm)) != 0) {
    zmq_close(socket_);
    zmq_ctx_destroy(context_);
    throw std::runtime_error("Failed to set send HWM");
  }

  int rc;
  if (bind) {
    rc = zmq_bind(socket_, endpoint_.c_str());
  } else {
    rc = zmq_connect(socket_, endpoint_.c_str());
  }

  if (rc != 0) {
    zmq_close(socket_);
    zmq_ctx_destroy(context_);
    throw std::runtime_error(std::string(bind ? "Failed to bind to endpoint: " : "Failed to connect to endpoint: ") + endpoint_);
  }

  connected_ = true;

  std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

Pusher::~Pusher() {
  connected_ = false;
  if (socket_) {
    zmq_close(socket_);
  }
  if (context_) {
    zmq_ctx_destroy(context_);
  }
}

bool Pusher::push(const std::vector<uint8_t> &data) {
  if (!connected_) {
    return false;
  }

  int rc = zmq_send(socket_, data.data(), data.size(), ZMQ_DONTWAIT);
  if (rc == -1) {
    if (errno == EAGAIN) {
      return false;
    }
    std::cerr << "Error pushing message: " << zmq_strerror(errno) << std::endl;
    return false;
  }

  return true;
}

bool Pusher::connectTo(const std::string &endpoint) {
  if (!socket_) {
    return false;
  }

  int rc = zmq_connect(socket_, endpoint.c_str());
  if (rc != 0) {
    std::cerr << "Failed to connect to endpoint: " << endpoint << std::endl;
    return false;
  }

  return true;
}

Puller::Puller(const std::string &endpoint, int timeout_ms, bool bind)
    : context_(nullptr), socket_(nullptr), endpoint_(endpoint),
      timeout_ms_(timeout_ms), connected_(false) {

  context_ = zmq_ctx_new();
  if (!context_) {
    throw std::runtime_error("Failed to create ZeroMQ context");
  }

  socket_ = zmq_socket(context_, ZMQ_PULL);
  if (!socket_) {
    zmq_ctx_destroy(context_);
    throw std::runtime_error("Failed to create ZeroMQ PULL socket");
  }

  int rcvhwm = 1000;
  if (zmq_setsockopt(socket_, ZMQ_RCVHWM, &rcvhwm, sizeof(rcvhwm)) != 0) {
    zmq_close(socket_);
    zmq_ctx_destroy(context_);
    throw std::runtime_error("Failed to set receive HWM");
  }

  if (zmq_setsockopt(socket_, ZMQ_RCVTIMEO, &timeout_ms_, sizeof(timeout_ms_)) != 0) {
    zmq_close(socket_);
    zmq_ctx_destroy(context_);
    throw std::runtime_error("Failed to set receive timeout");
  }

  int rc;
  if (bind) {
    rc = zmq_bind(socket_, endpoint_.c_str());
  } else {
    rc = zmq_connect(socket_, endpoint_.c_str());
  }

  if (rc != 0) {
    zmq_close(socket_);
    zmq_ctx_destroy(context_);
    throw std::runtime_error(std::string(bind ? "Failed to bind to endpoint: " : "Failed to connect to endpoint: ") + endpoint_);
  }

  connected_ = true;
}

Puller::~Puller() {
  connected_ = false;
  if (socket_) {
    zmq_close(socket_);
  }
  if (context_) {
    zmq_ctx_destroy(context_);
  }
}

bool Puller::pull(std::vector<uint8_t> &data) {
  if (!connected_) {
    return false;
  }

  zmq_msg_t msg;
  if (zmq_msg_init(&msg) != 0) {
    return false;
  }

  // Receive message
  int rc = zmq_msg_recv(&msg, socket_, 0);
  if (rc == -1) {
    zmq_msg_close(&msg);
    if (errno == EAGAIN || errno == EINTR) {
      // Timeout or interrupted
      return false;
    }
    std::cerr << "Error pulling message: " << zmq_strerror(errno) << std::endl;
    return false;
  }

  // Copy message data
  size_t size = zmq_msg_size(&msg);
  data.resize(size);
  std::memcpy(data.data(), zmq_msg_data(&msg), size);

  zmq_msg_close(&msg);
  return true;
}

void Puller::setTimeout(int timeout_ms) {
  timeout_ms_ = timeout_ms;
  if (socket_) {
    zmq_setsockopt(socket_, ZMQ_RCVTIMEO, &timeout_ms_, sizeof(timeout_ms_));
  }
}

bool Puller::connectTo(const std::string &endpoint) {
  if (!socket_) {
    return false;
  }

  int rc = zmq_connect(socket_, endpoint.c_str());
  if (rc != 0) {
    std::cerr << "Failed to connect to endpoint: " << endpoint << std::endl;
    return false;
  }

  return true;
}

} // namespace voyis
