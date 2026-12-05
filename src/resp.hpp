#pragma once

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace resp {

inline constexpr std::size_t max_request_size = 1024 * 1024;
inline constexpr std::size_t max_arguments = 16;

enum class ParseError {
  Incomplete,
  Invalid,
};

struct Command {
  std::array<std::string_view, max_arguments> args{};
  std::size_t argc = 0;
  std::size_t consumed = 0;
};

using ParseResult = std::expected<Command, ParseError>;

namespace detail {

inline constexpr std::size_t max_count_digits = 7;

inline std::expected<std::size_t, ParseError>
read_count(std::string_view input, std::size_t &offset, char prefix) {
  if (offset >= max_request_size) {
    return std::unexpected(ParseError::Invalid);
  }
  if (offset == input.size()) {
    return std::unexpected(ParseError::Incomplete);
  }
  if (input[offset] != prefix) {
    return std::unexpected(ParseError::Invalid);
  }

  const std::size_t digits = offset + 1;
  std::size_t cursor = digits;
  while (cursor < input.size() && input[cursor] >= '0' &&
         input[cursor] <= '9') {
    if (++cursor - digits > max_count_digits) {
      return std::unexpected(ParseError::Invalid);
    }
  }
  if (cursor + 2 > max_request_size) {
    return std::unexpected(ParseError::Invalid);
  }
  if (cursor == input.size()) {
    return std::unexpected(ParseError::Incomplete);
  }
  if (cursor == digits || input[cursor] != '\r') {
    return std::unexpected(ParseError::Invalid);
  }
  if (cursor + 1 == input.size()) {
    return std::unexpected(ParseError::Incomplete);
  }
  if (input[cursor + 1] != '\n') {
    return std::unexpected(ParseError::Invalid);
  }

  std::size_t count = 0;
  const auto [end, error] =
      std::from_chars(input.data() + digits, input.data() + cursor, count);
  if (error != std::errc{} || end != input.data() + cursor) {
    return std::unexpected(ParseError::Invalid);
  }
  offset = cursor + 2;
  return count;
}

} // namespace detail


inline ParseResult parse(std::string_view input) {
  Command command;
  const auto argc = detail::read_count(input, command.consumed, '*');
  if (!argc) {
    return std::unexpected(argc.error());
  }
  if (*argc == 0 || *argc > command.args.size()) {
    return std::unexpected(ParseError::Invalid);
  }
  command.argc = *argc;

  for (std::size_t i = 0; i < command.argc; ++i) {
    const auto length = detail::read_count(input, command.consumed, '$');
    if (!length) {
      return std::unexpected(length.error());
    }
    if (*length + 2 > max_request_size - command.consumed) {
      return std::unexpected(ParseError::Invalid);
    }

    const std::size_t end = command.consumed + *length;
    if (end + 2 > input.size()) {
      return std::unexpected(ParseError::Incomplete);
    }
    if (input.substr(end, 2) != "\r\n") {
      return std::unexpected(ParseError::Invalid);
    }
    command.args[i] = input.substr(command.consumed, *length);
    command.consumed = end + 2;
  }
  return command;
}

inline void simple(std::string &out, std::string_view value) {
  out += '+';
  out += value;
  out += "\r\n";
}

inline void error(std::string &out, std::string_view message) {
  out += "-ERR ";
  out += message;
  out += "\r\n";
}

inline void integer(std::string &out, std::int64_t value) {
  out += ':';
  out += std::to_string(value);
  out += "\r\n";
}

inline void bulk(std::string &out, std::string_view value) {
  out += '$';
  out += std::to_string(value.size());
  out += "\r\n";
  out += value;
  out += "\r\n";
}

inline void null(std::string &out) { out += "$-1\r\n"; }

inline void array(std::string &out, std::size_t count) {
  out += '*';
  out += std::to_string(count);
  out += "\r\n";
}

} // namespace resp
