#include "cli/cli.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "tsp/geometry.hpp"
#include "tsp/metric.hpp"
#include "tsp/solver_factory.hpp"

namespace tsp::cli {
namespace {

Command parse(std::initializer_list<std::string_view> args) {
  const std::vector<std::string_view> list(args);
  return parseCommandLine(list);
}

RunOptions parseRun(std::initializer_list<std::string_view> args) {
  const Command command = parse(args);
  EXPECT_TRUE(std::holds_alternative<RunOptions>(command));
  return std::get<RunOptions>(command);
}

std::string parseError(std::initializer_list<std::string_view> args) {
  try {
    (void)parse(args);
  } catch (const UsageError& error) {
    return error.what();
  }
  return "";
}

TEST(ParseCommandLine, ModeForms) {
  EXPECT_EQ(parseRun({"-m", "MST"}).mode, Mode::kMst);
  EXPECT_EQ(parseRun({"--mode", "FASTTSP"}).mode, Mode::kFastTsp);
  EXPECT_EQ(parseRun({"--mode=OPTTSP"}).mode, Mode::kOptTsp);
  EXPECT_EQ(parseRun({"-mOPTTSP"}).mode, Mode::kOptTsp);
  EXPECT_EQ(parseRun({"-m", "MST", "-m", "FASTTSP"}).mode, Mode::kFastTsp);
}

TEST(ParseCommandLine, Defaults) {
  const RunOptions options = parseRun({"-m", "MST"});
  EXPECT_FALSE(options.algorithm.has_value());
  EXPECT_FALSE(options.printStats);
  EXPECT_FALSE(options.timeLimit.has_value());
  EXPECT_FALSE(options.svgPath.has_value());
}

TEST(ParseCommandLine, AllOptions) {
  const RunOptions options =
      parseRun({"-m", "FASTTSP", "-a", "nn+2opt", "-s", "--time-limit", "250", "--svg", "out.svg"});
  EXPECT_EQ(options.mode, Mode::kFastTsp);
  EXPECT_EQ(options.algorithm, "nn+2opt");
  EXPECT_TRUE(options.printStats);
  EXPECT_EQ(options.timeLimit, std::chrono::milliseconds(250));
  EXPECT_EQ(options.svgPath, "out.svg");
}

TEST(ParseCommandLine, LongFormsWithEquals) {
  const RunOptions options =
      parseRun({"--mode=OPTTSP", "--algorithm=heldkarp", "--stats", "--time-limit=5", "--svg=x"});
  EXPECT_EQ(options.algorithm, "heldkarp");
  EXPECT_TRUE(options.printStats);
  EXPECT_EQ(options.timeLimit, std::chrono::milliseconds(5));
  EXPECT_EQ(options.svgPath, "x");
}

TEST(ParseCommandLine, ClusteredShortOptions) {
  const RunOptions options = parseRun({"-sm", "MST", "-t10"});
  EXPECT_TRUE(options.printStats);
  EXPECT_EQ(options.mode, Mode::kMst);
  EXPECT_EQ(options.timeLimit, std::chrono::milliseconds(10));
}

TEST(ParseCommandLine, HelpWinsWhereverItAppears) {
  EXPECT_TRUE(std::holds_alternative<HelpRequest>(parse({"-h"})));
  EXPECT_TRUE(std::holds_alternative<HelpRequest>(parse({"--help"})));
  EXPECT_TRUE(std::holds_alternative<HelpRequest>(parse({"-m", "MST", "-h"})));
  EXPECT_TRUE(std::holds_alternative<HelpRequest>(parse({"-sh"})));
}

TEST(ParseCommandLine, ErrorsAreProcessedInOrder) {
  // Like getopt, an error before -h is reported; -h before an error wins.
  EXPECT_EQ(parseError({"-m", "BAD", "-h"}), "Error: Invalid mode");
  EXPECT_TRUE(std::holds_alternative<HelpRequest>(parse({"-h", "-m", "BAD"})));
}

TEST(ParseCommandLine, MissingMode) {
  EXPECT_EQ(parseError({}), "Error: No mode specified");
  EXPECT_EQ(parseError({"-s"}), "Error: No mode specified");
}

TEST(ParseCommandLine, InvalidMode) {
  EXPECT_EQ(parseError({"-m", "mst"}), "Error: Invalid mode");
  EXPECT_EQ(parseError({"--mode", "TSP"}), "Error: Invalid mode");
  EXPECT_EQ(parseError({"--mode="}), "Error: Invalid mode");
}

TEST(ParseCommandLine, InvalidOptions) {
  for (const auto& args : std::vector<std::vector<std::string_view>>{
           {"-x"},
           {"--bogus"},
           {"-m"},
           {"--mode"},
           {"-m", "MST", "extra"},
           {"-"},
           {"-m", "MST", "--", "extra"},
           {"--s", "-m", "MST"},
           {"--=MST"},
           {"--stats=yes", "-m", "MST"},
           {"-m", "MST", "--svg"},
       }) {
    try {
      (void)parseCommandLine(args);
      ADD_FAILURE() << "expected an error for " << args.front();
    } catch (const UsageError& error) {
      EXPECT_STREQ(error.what(), "Error: Invalid command line option");
    }
  }
}

TEST(ParseCommandLine, DoubleDashEndsOptions) {
  EXPECT_EQ(parseRun({"-m", "MST", "--"}).mode, Mode::kMst);
  EXPECT_EQ(parseError({"--"}), "Error: No mode specified");
}

TEST(ParseCommandLine, UniqueLongPrefixes) {
  EXPECT_EQ(parseRun({"--mod", "OPTTSP"}).mode, Mode::kOptTsp);
  EXPECT_EQ(parseRun({"--m=FASTTSP"}).mode, Mode::kFastTsp);
  const RunOptions options =
      parseRun({"-m", "MST", "--st", "--sv", "x.svg", "--time=7", "--alg", "kruskal"});
  EXPECT_TRUE(options.printStats);
  EXPECT_EQ(options.svgPath, "x.svg");
  EXPECT_EQ(options.timeLimit, std::chrono::milliseconds(7));
  EXPECT_EQ(options.algorithm, "kruskal");
  EXPECT_TRUE(std::holds_alternative<HelpRequest>(parse({"--he"})));
}

TEST(ParseCommandLine, AcceptsHugeTimeLimit) {
  EXPECT_EQ(parseRun({"-m", "FASTTSP", "-t", "9223372036854775807"}).timeLimit,
            std::chrono::milliseconds::max());
}

TEST(ParseCommandLine, InvalidTimeLimits) {
  for (const std::string_view value : {"0", "-5", "abc", "10ms", ""}) {
    EXPECT_EQ(parseError({"-m", "FASTTSP", "--time-limit", value}), "Error: Invalid time limit")
        << value;
  }
}

TEST(ResolveMstAlgorithm, DefaultsToPrim) {
  EXPECT_EQ(resolveMstAlgorithm(std::nullopt).name, "prim");
  EXPECT_EQ(&resolveMstAlgorithm(std::nullopt), &mstAlgorithms().front());
  EXPECT_EQ(resolveMstAlgorithm("prim").name, "prim");
  EXPECT_EQ(resolveMstAlgorithm("kruskal").name, "kruskal");
  EXPECT_THROW((void)resolveMstAlgorithm("bnb"), UnknownAlgorithmError);
}

TEST(ResolveMstAlgorithm, EveryAlgorithmFindsTheSameTree) {
  const std::vector<Point> points{{6, 1}, {2, 3}, {-5, -4}, {-1, 6}, {0, -1}};
  for (const MstAlgorithm& algorithm : mstAlgorithms()) {
    EXPECT_NEAR(algorithm.compute(ZoneRestrictedMetric(points)).weight, 19.017864, 1e-6)
        << algorithm.name;
  }
}

TEST(Usage, DocumentsModesOptionsAndAlgorithms) {
  const std::string text = usage(SolverFactory::withBuiltins());
  for (const char* expected : {"Usage: zoo -m MODE", "FASTTSP", "--time-limit", "--svg", "kruskal",
                               "insertion", "farthest", "2opt", "oropt", "bnb", "heldkarp"}) {
    EXPECT_NE(text.find(expected), std::string::npos) << expected;
  }
}

/// Result of running the program in-process.
struct RunResult {
  int exitCode;
  std::string out;
  std::string err;
};

RunResult runZoo(std::initializer_list<std::string_view> args, const std::string& input) {
  const std::vector<std::string_view> list(args);
  std::istringstream in(input);
  std::ostringstream out;
  std::ostringstream err;
  const int exitCode = run(list, in, out, err);
  return {exitCode, out.str(), err.str()};
}

constexpr const char* kSpecInput = "5\n6 1\n2 3\n-5 -4\n-1 6\n0 -1\n";

TEST(Run, MstSpecExample) {
  const RunResult result = runZoo({"-m", "MST"}, kSpecInput);
  EXPECT_EQ(result.exitCode, 0);
  EXPECT_EQ(result.out, "19.02\n0 1\n2 4\n1 3\n1 4\n");
  EXPECT_EQ(result.err, "");
}

TEST(Run, KruskalReportsSameWeight) {
  const RunResult result = runZoo({"-m", "MST", "-a", "kruskal"}, kSpecInput);
  EXPECT_EQ(result.exitCode, 0);
  EXPECT_EQ(result.out.substr(0, 6), "19.02\n");
}

TEST(Run, TourModesOnSpecExample) {
  for (const auto mode : {"FASTTSP", "OPTTSP"}) {
    const RunResult result = runZoo({"-m", mode}, kSpecInput);
    EXPECT_EQ(result.exitCode, 0);
    EXPECT_EQ(result.out.substr(0, 6), "31.64\n") << mode;
    EXPECT_EQ(result.out.substr(6, 2), "0 ") << mode;
  }
}

TEST(Run, TinyInstancesInEveryMode) {
  for (const auto mode : {"MST", "FASTTSP", "OPTTSP"}) {
    EXPECT_EQ(runZoo({"-m", mode}, "0\n").exitCode, 0) << mode;
    EXPECT_EQ(runZoo({"-m", mode}, "1\n5 5\n").exitCode, 0) << mode;
  }
  EXPECT_EQ(runZoo({"-m", "FASTTSP"}, "0\n").out, "0.00\n\n");
  EXPECT_EQ(runZoo({"-m", "OPTTSP"}, "1\n5 5\n").out, "0.00\n0 \n");
  EXPECT_EQ(runZoo({"-m", "OPTTSP"}, "2\n0 0\n3 4\n").out, "10.00\n0 1 \n");
  EXPECT_EQ(runZoo({"-m", "MST"}, "2\n0 0\n3 4\n").out, "5.00\n0 1\n");
}

TEST(Run, HelpGoesToStdout) {
  const RunResult result = runZoo({"--help"}, "");
  EXPECT_EQ(result.exitCode, 0);
  EXPECT_NE(result.out.find("Usage:"), std::string::npos);
  EXPECT_EQ(result.err, "");
}

TEST(Run, ErrorsGoToStderrWithExitCodeOne) {
  struct Case {
    std::vector<std::string_view> args;
    std::string input;
    std::string message;
  };
  const std::vector<Case> cases{
      {{"-m", "BAD"}, kSpecInput, "Error: Invalid mode\n"},
      {{}, kSpecInput, "Error: No mode specified\n"},
      {{"-q"}, kSpecInput, "Error: Invalid command line option\n"},
      {{"-m", "MST"}, "2\n1 1\n-1 -1\n", "Cannot construct MST\n"},
      {{"-m", "MST"},
       "3\n1 1\n",
       "Error: Invalid input: expected 3 vertices but input ended after 1\n"},
      {{"-m", "OPTTSP"},
       "-1\n",
       "Error: Invalid input: vertex count must be non-negative, got -1\n"},
      {{"-m", "FASTTSP", "-a", "magic"},
       kSpecInput,
       "Error: Unknown algorithm 'magic' (see --help)\n"},
      {{"-m", "MST", "-a", "nn"}, kSpecInput, "Error: Unknown algorithm 'nn' (see --help)\n"},
      {{"-m", "MST"}, "2.5\n0 0\n1 1\n", "Error: Invalid input: malformed vertex count\n"},
  };
  for (const Case& testCase : cases) {
    std::istringstream in(testCase.input);
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(run(testCase.args, in, out, err), 1) << testCase.message;
    EXPECT_EQ(err.str(), testCase.message);
    EXPECT_EQ(out.str(), "");
  }
}

TEST(Run, HeldKarpRejectsLargeInstance) {
  std::string input = "25\n";
  for (int i = 0; i < 25; ++i) {
    input += std::to_string(i) + " " + std::to_string(i * i % 17) + "\n";
  }
  const RunResult result = runZoo({"-m", "OPTTSP", "-a", "heldkarp"}, input);
  EXPECT_EQ(result.exitCode, 1);
  EXPECT_EQ(result.err, "Error: Held-Karp supports at most 20 vertices, got 25\n");
}

TEST(Run, StatsGoToStderr) {
  const RunResult result = runZoo({"-m", "OPTTSP", "-s"}, kSpecInput);
  EXPECT_EQ(result.exitCode, 0);
  for (const char* key :
       {"algorithm         bnb", "vertices          5", "cost              31.64", "wall time",
        "nodes expanded", "nodes pruned", "root lower bound", "proven optimal    yes"}) {
    EXPECT_NE(result.err.find(key), std::string::npos) << key;
  }
}

TEST(Run, WritesSvgFile) {
  const std::filesystem::path path =
      std::filesystem::temp_directory_path() / "tsp_cli_test_tour.svg";
  const std::string pathText = path.string();
  const RunResult result = runZoo({"-m", "FASTTSP", "--svg", pathText}, kSpecInput);
  EXPECT_EQ(result.exitCode, 0);
  std::ifstream file(path);
  const std::string svg((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  EXPECT_NE(svg.find("<polygon "), std::string::npos);
  std::filesystem::remove(path);
}

TEST(Run, HugeTimeLimitMeansUnlimited) {
  for (const auto mode : {"FASTTSP", "OPTTSP"}) {
    const RunResult result = runZoo({"-m", mode, "-t", "9223372036854775807"}, kSpecInput);
    EXPECT_EQ(result.exitCode, 0) << mode;
    EXPECT_EQ(result.out.substr(0, 6), "31.64\n") << mode;
    EXPECT_EQ(result.err, "") << mode;
  }
}

TEST(Run, OptTspWarnsWhenTimeLimitStopsTheSearch) {
  // 60 random points: branch and bound cannot prove optimality within 1 ms.
  std::string input = "60\n";
  for (int i = 0; i < 60; ++i) {
    input += std::to_string(i * 7919 % 1000) + " " + std::to_string(i * 104729 % 997) + "\n";
  }
  const RunResult result = runZoo({"-m", "OPTTSP", "-t", "1"}, input);
  EXPECT_EQ(result.exitCode, 0);
  EXPECT_EQ(result.err, "Warning: time limit reached; the tour is not proven optimal\n");
  EXPECT_FALSE(result.out.empty());
}

TEST(Run, FailedRunLeavesExistingSvgUntouched) {
  const std::filesystem::path path =
      std::filesystem::temp_directory_path() / "tsp_cli_test_keep.svg";
  std::ofstream(path) << "previous drawing";
  const std::string pathText = path.string();
  const RunResult result = runZoo({"-m", "MST", "--svg", pathText}, "2\n1 1\n-1 -1\n");
  EXPECT_EQ(result.exitCode, 1);
  EXPECT_EQ(result.err, "Cannot construct MST\n");
  std::ifstream file(path);
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  EXPECT_EQ(text, "previous drawing");
  EXPECT_FALSE(std::filesystem::exists(pathText + ".partial"));
  std::filesystem::remove(path);
}

TEST(Run, ReportsSvgWriteFailure) {
  // /dev/full accepts open() but fails every write; the error surfaces when the file is flushed.
  if (!std::filesystem::exists("/dev/full")) {
    GTEST_SKIP() << "/dev/full is not available";
  }
  const RunResult result = runZoo({"-m", "MST", "--svg", "/dev/full"}, kSpecInput);
  EXPECT_EQ(result.exitCode, 1);
  EXPECT_EQ(result.err, "Error: Failed writing SVG file '/dev/full'\n");
}

TEST(Run, UnwritableSvgPathFailsBeforeSolving) {
  const RunResult result = runZoo({"-m", "MST", "--svg", "/nonexistent-dir/tour.svg"}, kSpecInput);
  EXPECT_EQ(result.exitCode, 1);
  EXPECT_EQ(result.err, "Error: Cannot open SVG file '/nonexistent-dir/tour.svg'\n");
  EXPECT_EQ(result.out, "");
}

}  // namespace
}  // namespace tsp::cli
