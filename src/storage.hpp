#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

template <std::size_t N> class Storage {
  static_assert(N > 0);

public:
  void set(std::string_view key, std::string_view value) {
    auto &shard = shard_for(key);
    std::scoped_lock lock{shard.mutex};
    shard.data.insert_or_assign(std::string{key}, std::string{value});
  }
  std::optional<std::string> get(std::string_view key) {
    auto &shard = shard_for(key);
    std::scoped_lock lock{shard.mutex};

    const auto it = shard.data.find(key);

    if (it == shard.data.end()) {
      return std::nullopt;
    }

    return it->second;
  }
  bool erase(std::string_view key) {
    auto &shard = shard_for(key);
    std::scoped_lock lock{shard.mutex};

    const auto it = shard.data.find(key);

    if (it == shard.data.end()) {
      return false;
    }

    shard.data.erase(it);

    return true;
  }
  bool exists(std::string_view key) {
    auto &shard = shard_for(key);
    std::scoped_lock lock{shard.mutex};
    return shard.data.contains(key);
  }

private:
  struct StringHash {
    using is_transparent = void;

    std::size_t operator()(std::string_view key) const noexcept {
      return std::hash<std::string_view>{}(key);
    }
  };

  struct Shard {
    std::mutex mutex;
    std::unordered_map<std::string, std::string, StringHash, std::equal_to<>>
        data;
  };

  std::array<Shard, N> shards_;

  Shard &shard_for(std::string_view key) {
    return shards_[StringHash{}(key) % N];
  }
};
