#include <iostream>
#include <string_view>
#include <vector>

#include "cli/cli.hpp"

int main(int argc, char** argv) {
  std::ios_base::sync_with_stdio(false);
  const std::vector<std::string_view> args(argv + 1, argv + argc);
  return tsp::cli::run(args, std::cin, std::cout, std::cerr);
}
