#pragma once

#include "fd.hpp"

#include <cerrno>
#include <cstddef>
#include <string>
#include <sys/socket.h>
#include <utility>

enum class IoResult {
  Done,
  Pending,
  Closed,
  Error,
};

struct Connection {
  explicit Connection(UniqueFd socket) : fd(std::move(socket)) {}

  UniqueFd fd;
  std::string input;
  std::string output;

  IoResult receive() {
    char buffer[8192];
    for (;;) {
      const auto count = ::recv(fd.get(), buffer, sizeof(buffer), 0);
      if (count > 0) {
        input.append(buffer, static_cast<std::size_t>(count));
        return IoResult::Done;
      }
      if (count == 0) {
        return IoResult::Closed;
      }
      if (errno == EINTR) {
        continue;
      }
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        return IoResult::Pending;
      }
      return IoResult::Error;
    }
  }

  IoResult flush() {
    while (sent_ < output.size()) {
      const auto count = ::send(fd.get(), output.data() + sent_,
                                output.size() - sent_, MSG_NOSIGNAL);
      if (count > 0) {
        sent_ += static_cast<std::size_t>(count);
        continue;
      }
      if (count < 0 && errno == EINTR) {
        continue;
      }
      if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        return IoResult::Pending;
      }
      return IoResult::Error;
    }
    output.clear();
    sent_ = 0;
    return IoResult::Done;
  }

private:
  std::size_t sent_ = 0;
};
