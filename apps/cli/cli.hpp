#pragma once

#include <chrono>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>

#include "tsp/metric.hpp"
#include "tsp/mst.hpp"
#include "tsp/solver_factory.hpp"

namespace tsp::cli {

enum class Mode : std::uint8_t { kMst, kFastTsp, kOptTsp };

struct HelpRequest {};

struct RunOptions {
  Mode mode = Mode::kMst;
  std::optional<std::string> algorithm;  // unset means the mode's default
  bool printStats = false;
  std::optional<std::chrono::milliseconds> timeLimit;
  std::optional<std::string> svgPath;
};

using Command = std::variant<HelpRequest, RunOptions>;

// what() is the exact line printed on stderr.
class UsageError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// MST algorithms return a tree, not a tour, so they have their own registry instead of
// SolverFactory.
struct MstAlgorithm {
  std::string_view name;
  std::string_view summary;
  MstResult (*compute)(const ZoneRestrictedMetric& metric);
};

inline constexpr std::string_view kProgramName = "zoo";
inline constexpr std::string_view kDefaultFastAlgorithm = "insertion+2opt+oropt";
inline constexpr std::string_view kDefaultOptAlgorithm = "bnb";
inline constexpr std::chrono::milliseconds kDefaultFastTimeLimit{1000};

// Follows getopt_long: clustered short options ("-sm MST"), "--opt=value", unique prefixes of
// long options ("--mod MST") and "--". Stops at the first -h/--help. Throws UsageError.
[[nodiscard]] Command parseCommandLine(std::span<const std::string_view> args);

// The default comes first.
[[nodiscard]] std::span<const MstAlgorithm> mstAlgorithms() noexcept;

[[nodiscard]] const MstAlgorithm& resolveMstAlgorithm(const std::optional<std::string>& name);

[[nodiscard]] std::string usage(const SolverFactory& factory);

// Returns the exit code: 0 on success, 1 after printing an error to `err`.
int run(std::span<const std::string_view> args, std::istream& in, std::ostream& out,
        std::ostream& err);

}  // namespace tsp::cli
