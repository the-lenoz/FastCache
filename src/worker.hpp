#pragma once

#include "connection.hpp"
#include "fd.hpp"
#include "resp.hpp"
#include "socket.hpp"
#include "storage.hpp"
#include "executor.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unordered_map>

template <std::size_t N> class Worker {
public:
  Worker(Storage<N> &storage, std::uint16_t port)
      : storage_{storage}, listener_{make_listener(port)},
        epoll_{make_epoll()} {
    epoll_add(epoll_.get(), listener_.get(), EPOLLIN);
  }
  void run() {
    std::array<epoll_event, 128> events{};

    while (true) {
      int count = ::epoll_wait(epoll_.get(), events.data(), events.size(), -1);
      if (count < 0 && errno == EINTR) {
        continue;
      }
      check(count, "epoll_wait");
      for (int i = 0; i < count; ++i) {
        const auto &event = events[i];
        const int fd = event.data.fd;
        if (fd == listener_.get()) {
          accept_clients();
        } else {
          handle_client(fd, event.events);
        }
      }
    }
  }

private:
  static constexpr std::uint32_t read_events = EPOLLIN | EPOLLRDHUP;
  static constexpr std::size_t reply_batch_size = 1024 * 1024;

  struct Client {
    Connection conn;
    std::uint32_t events = read_events;
    bool close_after_write = false;
  };

  Storage<N> &storage_;
  UniqueFd listener_;
  UniqueFd epoll_;
  std::unordered_map<int, Client> clients_;

  void accept_clients() {
    while (true) {
      int fd = ::accept4(listener_.get(), nullptr, nullptr,
                         SOCK_NONBLOCK | SOCK_CLOEXEC);
      if (fd < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
          return;
        }
        if (errno == EINTR || ECONNABORTED) {
          continue;
        }
        check(fd, "accept4");
      }

      UniqueFd socket{fd};
      set_tcp_nodelay(fd);
      epoll_add(epoll_.get(), fd, read_events);
      clients_.emplace(fd, Client{Connection{std::move(socket)}});
    }
  }
  void watch(Client &client, std::uint32_t events) {
    if (client.events != events) {
      epoll_mod(epoll_.get(), client.conn.fd.get(), events);
      client.events = events;
    }
  }
  void process_commands(Client &client) {
    auto &conn = client.conn;
    const std::string_view input{conn.input};
    std::size_t offset = 0;

    while (offset < input.size() && conn.output.size() < reply_batch_size) {
      const auto command = resp::parse(input.substr(offset));

      if (!command) {
        if (command.error() == resp::ParseError::Invalid) {
          resp::error(conn.output, "protocol error");
        }
        break;
      }
      execute(storage_, *command, conn.output);
      offset += command->consumed;
    }
    conn.input.erase(0, offset);
  }
  void handle_client(int fd, std::uint32_t events) {
    const auto it = clients_.find(fd);
    if (it == clients_.end()) {
      return;
    }
    if (events & (EPOLLERR | EPOLLHUP)) {
      clients_.erase(it);
      return;
    }
    auto &client = it->second;
    auto &conn = client.conn;

    if (conn.output.empty() && (events & read_events)) {
      const auto result = conn.receive();
      if (result == IoResult::Error || result == IoResult::Closed) {
        clients_.erase(it);
        return;
      }
    }
    while (true) {
      if (!conn.output.empty()) {
        auto result = conn.flush();
        if (result == IoResult::Pending) {
          watch(client, EPOLLOUT);
          return;
        }
        if (result == IoResult::Error) {
          clients_.erase(it);
          return;
        }
      }
      if (client.close_after_write) {
        clients_.erase(it);
        return;
      }

      process_commands(client);
      if (conn.output.empty()) {
        watch(client, read_events);
        return;
      }
    }
  }
};
