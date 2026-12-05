#pragma once

#include <cerrno>
#include <system_error>
#include <unistd.h>
#include <utility>

class UniqueFd {
  int fd_{-1};

public:
  explicit UniqueFd(int fd = -1) noexcept : fd_(fd) {}
  ~UniqueFd() noexcept { reset(); }
  UniqueFd(const UniqueFd &) = delete;
  UniqueFd &operator=(const UniqueFd &) = delete;

  UniqueFd(UniqueFd &&other) noexcept : fd_(std::exchange(other.fd_, -1)) {}

  UniqueFd &operator=(UniqueFd &&other) noexcept {
    if (this != &other) {
      reset();
      fd_ = std::exchange(other.fd_, -1);
    }
    return *this;
  }
  void reset() noexcept {
    if (fd_ >= 0) {
      ::close(std::exchange(fd_, -1));
    }
  }
  int get() const noexcept { return fd_; }

  explicit operator bool() const noexcept { return fd_ >= 0; }
};

inline void check(int result, const char *message) {
  if (result < 0) {
    throw std::system_error(errno, std::generic_category(), message);
  }
}
