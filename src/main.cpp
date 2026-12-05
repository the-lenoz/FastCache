#include "storage.hpp"
#include "worker.hpp"
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <optional>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace {

struct Options {
  std::uint16_t port = 6380;
  unsigned thread_count = 1;
};

std::optional<Options> parse_options(int argc, char **argv) {
  Options options;
  for (int i = 1; i < argc; i += 2) {
    const std::string_view option = argv[i];
    if (i + 1 == argc || (option != "--port" && option != "--threads")) {
      std::cerr << "Usage: MyRedis [--port PORT] [--threads COUNT]\n";
      return std::nullopt;
    }

    const std::string_view value = argv[i + 1];
    unsigned number = 0;
    const auto [end, error] =
        std::from_chars(value.data(), value.data() + value.size(), number);
    const unsigned maximum = option == "--port" ? 65535 : 256;
    if (error != std::errc{} || end != value.data() + value.size() ||
        number == 0 || number > maximum) {
      std::cerr << "Invalid value for " << option << '\n';
      return std::nullopt;
    }

    if (option == "--port") {
      options.port = static_cast<std::uint16_t>(number);
    } else {
      options.thread_count = number;
    }
  }
  return options;
}

} // namespace

int main(int argc, char **argv) {
  const auto options = parse_options(argc, argv);
  if (!options) {
    return EXIT_FAILURE;
  }

  Storage<256> storage;

  std::vector<std::jthread> threads;

  auto options_val = options.value();

  try {
    threads.reserve(options_val.thread_count);
    for (unsigned i = 0; i < options_val.thread_count; ++i) {
      threads.emplace_back([&storage, &options_val] {
        try {
	  Worker worker{storage, options_val.port};
	  worker.run();
	  std::unreachable();
        } catch (const std::exception &error) {
          std::cerr << "worker failed: " << error.what() << '\n';
          return EXIT_FAILURE;
        }
      });
    }
  } catch (const std::exception &error) {
    std::cerr << "unable to start workers: " << error.what() << '\n';
    return EXIT_FAILURE;
  }

  for (auto &thread : threads) {
    thread.join();
  }

  return EXIT_SUCCESS;
}
