#include "cli/cli.hpp"

#include <array>
#include <charconv>
#include <cstdint>
#include <sstream>

namespace tsp::cli {
namespace {

constexpr std::string_view kInvalidOption = "Error: Invalid command line option";
constexpr std::string_view kInvalidMode = "Error: Invalid mode";
constexpr std::string_view kNoMode = "Error: No mode specified";
constexpr std::string_view kInvalidTimeLimit = "Error: Invalid time limit";

enum class OptionId : std::uint8_t { kHelp, kMode, kAlgorithm, kStats, kTimeLimit, kSvg };

struct OptionSpec {
  OptionId id;
  char shortName;  ///< '\0' when the option is long-only.
  std::string_view longName;
  bool takesValue;
};

constexpr std::array kOptions{
    OptionSpec{OptionId::kHelp, 'h', "help", false},
    OptionSpec{OptionId::kMode, 'm', "mode", true},
    OptionSpec{OptionId::kAlgorithm, 'a', "algorithm", true},
    OptionSpec{OptionId::kStats, 's', "stats", false},
    OptionSpec{OptionId::kTimeLimit, 't', "time-limit", true},
    OptionSpec{OptionId::kSvg, '\0', "svg", true},
};

constexpr std::array kMstAlgorithms{
    MstAlgorithm{"prim", "dense Prim, O(n^2) time and O(n) memory",
                 [](const ZoneRestrictedMetric& metric) { return PrimMst{}.compute(metric); }},
    MstAlgorithm{"kruskal", "Kruskal with union-find over all n^2/2 edges, O(n^2 log n)",
                 [](const ZoneRestrictedMetric& metric) { return KruskalMst{}.compute(metric); }},
};

[[noreturn]] void fail(std::string_view message) {
  throw UsageError(std::string(message));
}

[[nodiscard]] const OptionSpec* findShort(char name) noexcept {
  for (const OptionSpec& spec : kOptions) {
    if (spec.shortName != '\0' && spec.shortName == name) {
      return &spec;
    }
  }
  return nullptr;
}

/// An exact name, or else a prefix of exactly one long option name (as getopt_long allows).
[[nodiscard]] const OptionSpec* findLong(std::string_view name) noexcept {
  const OptionSpec* match = nullptr;
  for (const OptionSpec& spec : kOptions) {
    if (spec.longName == name) {
      return &spec;
    }
    if (!name.empty() && spec.longName.starts_with(name)) {
      if (match != nullptr) {
        return nullptr;  // Ambiguous, e.g. "--s" for --stats and --svg.
      }
      match = &spec;
    }
  }
  return match;
}

[[nodiscard]] Mode parseMode(std::string_view value) {
  if (value == "MST") {
    return Mode::kMst;
  }
  if (value == "FASTTSP") {
    return Mode::kFastTsp;
  }
  if (value == "OPTTSP") {
    return Mode::kOptTsp;
  }
  fail(kInvalidMode);
}

[[nodiscard]] std::chrono::milliseconds parseTimeLimit(std::string_view value) {
  std::int64_t milliseconds = 0;
  const char* end = value.data() + value.size();
  const auto [parsedEnd, error] = std::from_chars(value.data(), end, milliseconds);
  if (error != std::errc{} || parsedEnd != end || milliseconds <= 0) {
    fail(kInvalidTimeLimit);
  }
  return std::chrono::milliseconds(milliseconds);
}

/// Accumulates options; apply() returns true when parsing should stop because help was asked.
class OptionCollector {
 public:
  bool apply(const OptionSpec& spec, std::string_view value) {
    switch (spec.id) {
      case OptionId::kHelp:
        return true;
      case OptionId::kMode:
        options_.mode = parseMode(value);
        modeGiven_ = true;
        break;
      case OptionId::kAlgorithm:
        options_.algorithm = std::string(value);
        break;
      case OptionId::kStats:
        options_.printStats = true;
        break;
      case OptionId::kTimeLimit:
        options_.timeLimit = parseTimeLimit(value);
        break;
      case OptionId::kSvg:
        options_.svgPath = std::string(value);
        break;
    }
    return false;
  }

  [[nodiscard]] RunOptions finish() const {
    if (!modeGiven_) {
      fail(kNoMode);
    }
    return options_;
  }

 private:
  RunOptions options_;
  bool modeGiven_ = false;
};

}  // namespace

Command parseCommandLine(std::span<const std::string_view> args) {
  OptionCollector collector;
  // Takes the value that follows option `index`, or fails if there is none.
  const auto nextValue = [&args](std::size_t& index) {
    if (index + 1 >= args.size()) {
      fail(kInvalidOption);
    }
    return args[++index];
  };

  for (std::size_t i = 0; i < args.size(); ++i) {
    const std::string_view arg = args[i];
    if (arg == "--") {
      if (i + 1 != args.size()) {
        fail(kInvalidOption);  // Only positional arguments may follow, and none are accepted.
      }
      break;
    }
    if (arg.starts_with("--")) {
      const std::string_view body = arg.substr(2);
      const std::size_t equals = body.find('=');
      const OptionSpec* spec = findLong(body.substr(0, equals));
      if (spec == nullptr) {
        fail(kInvalidOption);
      }
      std::string_view value;
      if (equals != std::string_view::npos) {
        if (!spec->takesValue) {
          fail(kInvalidOption);
        }
        value = body.substr(equals + 1);
      } else if (spec->takesValue) {
        value = nextValue(i);
      }
      if (collector.apply(*spec, value)) {
        return HelpRequest{};
      }
      continue;
    }

    if (arg.size() < 2 || arg.front() != '-') {
      fail(kInvalidOption);  // Positional arguments are not accepted.
    }
    for (std::size_t position = 1; position < arg.size(); ++position) {
      const OptionSpec* spec = findShort(arg[position]);
      if (spec == nullptr) {
        fail(kInvalidOption);
      }
      if (!spec->takesValue) {
        if (collector.apply(*spec, {})) {
          return HelpRequest{};
        }
        continue;
      }
      // The rest of the cluster is the value ("-mMST"); otherwise the next argument is.
      std::string_view value = arg.substr(position + 1);
      if (value.empty()) {
        value = nextValue(i);
      }
      if (collector.apply(*spec, value)) {
        return HelpRequest{};
      }
      break;
    }
  }
  return collector.finish();
}

std::span<const MstAlgorithm> mstAlgorithms() noexcept {
  return kMstAlgorithms;
}

const MstAlgorithm& resolveMstAlgorithm(const std::optional<std::string>& name) {
  if (!name) {
    return kMstAlgorithms.front();
  }
  for (const MstAlgorithm& algorithm : kMstAlgorithms) {
    if (algorithm.name == *name) {
      return algorithm;
    }
  }
  throw UnknownAlgorithmError(*name);
}

std::string usage(const SolverFactory& factory) {
  std::ostringstream text;
  const auto row = [&text](std::string_view indent, std::string_view name,
                           std::string_view summary) {
    constexpr std::size_t kNameWidth = 12;
    text << indent << name;
    text << std::string(name.size() < kNameWidth ? kNameWidth - name.size() : 1, ' ');
    text << summary << '\n';
  };

  text << "Usage: " << kProgramName << " -m MODE [options] < input\n\n"
       << "Reads N, then N lines of integer coordinates \"x y\", from standard input.\n\n"
       << "Modes:\n";
  row("  ", "MST", "minimum spanning tree; wild and safe vertices connect only via border");
  row("  ", "FASTTSP",
      "heuristic tour (default algorithm: " + std::string(kDefaultFastAlgorithm) + ")");
  row("  ", "OPTTSP",
      "optimal tour (default algorithm: " + std::string(kDefaultOptAlgorithm) + ")");

  text << "\nOptions:\n"
       << "  -h, --help              show this message and exit\n"
       << "  -m, --mode MODE         MST, FASTTSP or OPTTSP (required)\n"
       << "  -a, --algorithm NAME    algorithm to run instead of the mode default (see below)\n"
       << "  -s, --stats             print algorithm, size, cost, wall time, stage timings and\n"
       << "                          search counters to stderr\n"
       << "  -t, --time-limit MS     budget for improving the tour, in milliseconds (default: "
       << kDefaultFastTimeLimit.count() << "\n"
       << "                          for FASTTSP, none otherwise; ignored in MST mode). The\n"
       << "                          first tour is always built in full; local search starts\n"
       << "                          the clock after it, branch and bound before seeding, and\n"
       << "                          both return their best tour when it expires. OPTTSP then\n"
       << "                          warns on stderr that the tour is not proven optimal.\n"
       << "      --svg FILE          write an SVG drawing of the tree or tour to FILE\n";

  text << "\nMST algorithms:\n";
  for (const MstAlgorithm& algorithm : kMstAlgorithms) {
    row("  ", algorithm.name, algorithm.summary);
  }

  text << "\nTour algorithms (FASTTSP and OPTTSP): an exact solver, or a pipeline\n"
       << "CONSTRUCTOR[+IMPROVER...] whose improvers repeat until none makes progress.\n"
       << "  Constructors:\n";
  for (const auto& entry : factory.constructors()) {
    row("    ", entry.name, entry.summary);
  }
  text << "  Improvers:\n";
  for (const auto& entry : factory.improvers()) {
    row("    ", entry.name, entry.summary);
  }
  text << "  Exact solvers:\n";
  for (const auto& entry : factory.solvers()) {
    row("    ", entry.name, entry.summary);
  }
  text << "  Examples: nn, insertion+2opt, insertion+2opt+oropt, farthest+2opt+oropt, bnb,\n"
       << "            heldkarp\n";
  return text.str();
}

}  // namespace tsp::cli
