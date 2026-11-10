#include <filesystem>
#include <fstream>
#include <istream>
#include <memory>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#include "cli/cli.hpp"
#include "tsp/instance.hpp"
#include "tsp/metric.hpp"
#include "tsp/mst.hpp"
#include "tsp/output.hpp"
#include "tsp/solver.hpp"
#include "tsp/svg.hpp"
#include "tsp/timing.hpp"

namespace tsp::cli {
namespace {

/// Writes "key<padding>value" lines for --stats.
class StatsPrinter {
 public:
  explicit StatsPrinter(std::ostream& out) : out_(out) {}

  void line(std::string_view key, std::string_view value) {
    constexpr std::size_t kKeyWidth = 18;
    out_ << key << std::string(key.size() < kKeyWidth ? kKeyWidth - key.size() : 1, ' ') << value
         << '\n';
  }

  void summary(std::string_view algorithm, std::size_t vertices, double cost,
               Milliseconds elapsed) {
    line("algorithm", algorithm);
    line("vertices", std::to_string(vertices));
    line("cost", formatCost(cost));
    line("wall time", formatFixed(elapsed.count(), 3) + " ms");
  }

  void stages(const std::vector<StageReport>& reports) {
    for (const StageReport& stage : reports) {
      line("stage", stage.name + ": cost " + formatCost(stage.cost) + ", " +
                        formatFixed(stage.elapsed.count(), 3) + " ms");
    }
  }

  void search(const SearchStats& stats, double cost) {
    line("nodes expanded", std::to_string(stats.nodesExpanded));
    line("nodes pruned", std::to_string(stats.nodesPruned));
    if (stats.rootLowerBound) {
      const double gap = cost > 0.0 ? (cost - *stats.rootLowerBound) / cost * 100.0 : 0.0;
      line("root lower bound",
           formatCost(*stats.rootLowerBound) + " (gap " + formatFixed(gap, 2) + "%)");
    }
    line("proven optimal", stats.provenOptimal ? "yes" : "no (time limit reached)");
  }

 private:
  std::ostream& out_;
};

/// The --svg output file, written so that a failed run never leaves a partial drawing behind.
///
/// The file is opened before solving, so a bad path fails fast. A regular file (or a new path) is
/// written to "<path>.partial" and renamed over the target only once the drawing is complete and
/// flushed without error; the destructor deletes the partial file if that never happens, so an
/// existing drawing at the path survives a failed run. Other targets, such as /dev/stdout, are
/// written directly.
class SvgFile {
 public:
  explicit SvgFile(std::filesystem::path target) : target_(std::move(target)) {
    std::error_code error;
    const bool special = std::filesystem::exists(target_, error) &&
                         !std::filesystem::is_regular_file(target_, error);
    if (!special) {
      partial_ = target_;
      partial_ += ".partial";
    }
    stream_.open(special ? target_ : partial_);
    if (!stream_) {
      throw std::runtime_error("Cannot open SVG file '" + target_.string() + "'");
    }
  }

  SvgFile(const SvgFile&) = delete;
  SvgFile& operator=(const SvgFile&) = delete;
  SvgFile(SvgFile&&) = delete;
  SvgFile& operator=(SvgFile&&) = delete;

  ~SvgFile() {
    if (!committed_ && !partial_.empty()) {
      stream_.close();
      std::error_code ignored;
      std::filesystem::remove(partial_, ignored);
    }
  }

  [[nodiscard]] std::ostream& stream() noexcept { return stream_; }

  /// Flushes and closes the file, then moves it into place. Throws if any write failed.
  void commit() {
    stream_.close();
    std::error_code error;
    if (stream_ && !partial_.empty()) {
      std::filesystem::rename(partial_, target_, error);
    }
    if (!stream_ || error) {
      throw std::runtime_error("Failed writing SVG file '" + target_.string() + "'");
    }
    committed_ = true;
  }

 private:
  std::filesystem::path target_;
  std::filesystem::path partial_;  ///< Empty when writing to the target directly.
  std::ofstream stream_;
  bool committed_ = false;
};

[[nodiscard]] std::unique_ptr<SvgFile> openSvgFile(const std::optional<std::string>& path) {
  return path ? std::make_unique<SvgFile>(*path) : nullptr;
}

int runMst(const RunOptions& options, std::istream& in, std::ostream& out, std::ostream& err) {
  const MstAlgorithm& algorithm = resolveMstAlgorithm(options.algorithm);
  const Instance instance = Instance::parse(in);
  const std::unique_ptr<SvgFile> svg = openSvgFile(options.svgPath);

  const Stopwatch stopwatch;
  const MstResult mst = algorithm.compute(ZoneRestrictedMetric(instance.points()));
  const Milliseconds elapsed = stopwatch.elapsed();

  writeMst(out, mst);
  if (svg) {
    writeMstSvg(svg->stream(), instance.points(), mst);
    svg->commit();
  }
  if (options.printStats) {
    StatsPrinter(err).summary(algorithm.name, instance.size(), mst.weight, elapsed);
  }
  return 0;
}

int runTour(const RunOptions& options, const SolverFactory& factory, std::istream& in,
            std::ostream& out, std::ostream& err) {
  const bool fast = options.mode == Mode::kFastTsp;
  const std::string spec =
      options.algorithm.value_or(std::string(fast ? kDefaultFastAlgorithm : kDefaultOptAlgorithm));
  const std::unique_ptr<Solver> solver = factory.create(spec);
  const Instance instance = Instance::parse(in);
  const std::unique_ptr<SvgFile> svg = openSvgFile(options.svgPath);

  SolveOptions solveOptions;
  solveOptions.timeLimit = options.timeLimit;
  if (!solveOptions.timeLimit && fast) {
    solveOptions.timeLimit = kDefaultFastTimeLimit;
  }

  const Stopwatch stopwatch;
  const SolveResult result = solver->solve(instance, solveOptions);
  const Milliseconds elapsed = stopwatch.elapsed();
  result.tour.validate(instance.size());

  writeTour(out, result.tour);
  if (svg) {
    writeTourSvg(svg->stream(), instance.points(), result.tour);
    svg->commit();
  }
  const std::optional<SearchStats>& search = result.stats.search;
  if (options.mode == Mode::kOptTsp && search.has_value() && !search->provenOptimal) {
    err << "Warning: time limit reached; the tour is not proven optimal\n";
  }
  if (options.printStats) {
    StatsPrinter stats(err);
    stats.summary(solver->name(), instance.size(), result.tour.cost(), elapsed);
    stats.stages(result.stats.stages);
    if (search.has_value()) {
      stats.search(*search, result.tour.cost());
    }
  }
  return 0;
}

}  // namespace

int run(std::span<const std::string_view> args, std::istream& in, std::ostream& out,
        std::ostream& err) {
  try {
    const SolverFactory factory = SolverFactory::withBuiltins();
    const Command command = parseCommandLine(args);
    if (std::holds_alternative<HelpRequest>(command)) {
      out << usage(factory);
      return 0;
    }
    const auto& options = std::get<RunOptions>(command);
    if (options.mode == Mode::kMst) {
      return runMst(options, in, out, err);
    }
    return runTour(options, factory, in, out, err);
  } catch (const UsageError& error) {
    err << error.what() << '\n';
  } catch (const UnknownAlgorithmError& error) {
    err << "Error: Unknown algorithm '" << error.spec() << "' (see --help)\n";
  } catch (const InputError& error) {
    err << "Error: Invalid input: " << error.what() << '\n';
  } catch (const DisconnectedGraphError&) {
    err << "Cannot construct MST\n";
  } catch (const std::exception& error) {
    err << "Error: " << error.what() << '\n';
  }
  return 1;
}

}  // namespace tsp::cli
