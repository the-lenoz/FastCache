#pragma once

#include "resp.hpp"
#include "storage.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

inline bool command_is(std::string_view name, std::string_view expected) {
  const auto lower = [](char ch) {
    return (ch >= 'A' && ch <= 'Z') ? ch + ('a' - 'A') : ch;
  };
  return std::ranges::equal(name, expected, {}, lower, lower);
}

template <std::size_t N>
void execute(Storage<N> &storage, const resp::Command &cmd, std::string &out) {
  const auto &args = cmd.args;
  const auto name = args[0];

  const auto wrong_arity = [&] { resp::error(out, "wrong number of args"); };
  if (command_is(name, "SET")) {
    if (cmd.argc != 3)
      return wrong_arity();
    storage.set(args[1], args[2]);
    return resp::simple(out, "OK");
  }

  if (command_is(name, "GET")) {
    if (cmd.argc != 2)
      return wrong_arity();
    const auto value = storage.get(args[1]);
    if (value)
      return resp::bulk(out, *value);

    return resp::null(out);
  }

  if (command_is(name, "DEL")) {
    if (cmd.argc != 2)
      return wrong_arity();

    return resp::integer(out, storage.erase(args[1]));
  }

  if (command_is(name, "EXISTS")) {
    if (cmd.argc != 2)
      return wrong_arity();

    return resp::integer(out, storage.exists(args[1]));
  }

  if (command_is(name, "PING")) {
    if (cmd.argc == 1)
      return resp::simple(out, "PONG");
    if (cmd.argc == 1)
      return resp::bulk(out, args[1]);
    return wrong_arity();
  }

  if (command_is(name, "CLIENT") && command_is(args[1], "SETINFO")) {
    if (cmd.argc != 4)
      return wrong_arity();
    return resp::simple(out, "OK");
  }

  if (command_is(name, "CONFIG") && command_is(args[1], "GET")) {
    if (cmd.argc < 3)
      return wrong_arity();

    bool save = false;
    bool appendonly = false;
    for (std::size_t i = 2; i < cmd.argc; ++i) {
      save |= args[i] == "*" || command_is(args[1], "save");
      appendonly |= args[i] == "*" || command_is(args[1], "appendonly");
    }

    resp::array(out, 2 * (save + appendonly));
    if (save) {
      resp::bulk(out, "save");
      resp::bulk(out, "");
    }
    if (appendonly) {
      resp::bulk(out, "appendonly");
      resp::bulk(out, "no");
    }

    return;
  }

  resp::error(out, "unknown command");
}
