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
  std::optional<std::string> algorithm;  ///< Unset means the default for the mode.
  bool printStats = false;
  std::optional<std::chrono::milliseconds> timeLimit;
  std::optional<std::string> svgPath;
};

using Command = std::variant<HelpRequest, RunOptions>;

/// A command-line or usage error; what() is the exact line to print on stderr.
class UsageError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/// An MST algorithm selectable with -a in MST mode. Tour algorithms come from SolverFactory; MST
/// algorithms return a tree rather than a tour, so they have this small registry of their own.
struct MstAlgorithm {
  std::string_view name;
  std::string_view summary;
  MstResult (*compute)(const ZoneRestrictedMetric& metric);
};

inline constexpr std::string_view kProgramName = "zoo";
inline constexpr std::string_view kDefaultFastAlgorithm = "insertion+2opt+oropt";
inline constexpr std::string_view kDefaultOptAlgorithm = "bnb";
/// FASTTSP improvement budget when --time-limit is not given.
inline constexpr std::chrono::milliseconds kDefaultFastTimeLimit{1000};

/// Parses arguments (excluding the program name) like getopt_long: short options may be
/// clustered ("-sm MST") and take their value attached or separately; long options accept
/// "--opt value" or "--opt=value" and may be abbreviated to any unique prefix ("--mod MST"); a
/// bare "--" ends the options. Positional arguments are rejected. Processing stops at the first
/// -h/--help. Throws UsageError.
[[nodiscard]] Command parseCommandLine(std::span<const std::string_view> args);

/// Every MST algorithm, the default (Prim) first.
[[nodiscard]] std::span<const MstAlgorithm> mstAlgorithms() noexcept;

/// Maps an -a value to an MST algorithm; unset selects the default. Throws UnknownAlgorithmError.
[[nodiscard]] const MstAlgorithm& resolveMstAlgorithm(const std::optional<std::string>& name);

/// The --help text, including every algorithm registered in `factory`.
[[nodiscard]] std::string usage(const SolverFactory& factory);

/// Runs the zoo program: parse, read the instance from `in`, solve, report. Returns the process
/// exit code (0 on success, 1 on any error, after printing it to `err`).
int run(std::span<const std::string_view> args, std::istream& in, std::ostream& out,
        std::ostream& err);

}  // namespace tsp::cli
