#pragma once

#include "fd.hpp"

#include <cstdint>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/epoll.h>
#include <sys/socket.h>

inline UniqueFd make_listener(std::uint16_t port) {
  const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  check(fd, "socket");
  UniqueFd listener{fd};

  const int enabled = 1;
  check(::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled)),
        "setsockopt SO_REUSEADDR");
  check(::setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &enabled, sizeof(enabled)),
        "setsockopt SO_REUSEPORT");

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(port);
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  check(::bind(fd, reinterpret_cast<const sockaddr *>(&address), sizeof(address)),
        "bind");
  check(::listen(fd, SOMAXCONN), "listen");
  return listener;
}

inline UniqueFd make_epoll() {
  const int fd = ::epoll_create1(EPOLL_CLOEXEC);
  check(fd, "epoll_create1");
  return UniqueFd{fd};
}

inline void epoll_add(int epoll_fd, int fd, std::uint32_t events) {
  epoll_event event{};
  event.events = events;
  event.data.fd = fd;
  check(::epoll_ctl(epoll_fd, EPOLL_CTL_ADD, fd, &event), "epoll_ctl ADD");
}

inline void epoll_mod(int epoll_fd, int fd, std::uint32_t events) {
  epoll_event event{};
  event.events = events;
  event.data.fd = fd;
  check(::epoll_ctl(epoll_fd, EPOLL_CTL_MOD, fd, &event), "epoll_ctl MOD");
}

inline void set_tcp_nodelay(int fd) {
  const int enabled = 1;
  check(::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &enabled, sizeof(enabled)),
        "setsockopt TCP_NODELAY");
}
