#pragma once

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "tsp/constructors.hpp"
#include "tsp/improvers.hpp"
#include "tsp/solver.hpp"

namespace tsp {

class UnknownAlgorithmError : public std::invalid_argument {
 public:
  explicit UnknownAlgorithmError(std::string_view spec)
      : std::invalid_argument("unknown algorithm '" + std::string(spec) + "'"), spec_(spec) {}

  [[nodiscard]] const std::string& spec() const noexcept { return spec_; }

 private:
  std::string spec_;
};

/// Registry that turns algorithm names into solver objects.
///
/// A spec is either the name of a standalone solver ("bnb", "heldkarp") or a pipeline:
/// a constructor name followed by any number of improver names, joined by '+'
/// ("nn", "insertion+2opt", "farthest+2opt+oropt"). New strategies plug in by registration,
/// without touching the parser or the CLI.
class SolverFactory {
 public:
  using ConstructorMaker = std::function<std::unique_ptr<TourConstructor>()>;
  using ImproverMaker = std::function<std::unique_ptr<TourImprover>()>;
  using SolverMaker = std::function<std::unique_ptr<Solver>()>;

  struct Description {
    std::string name;
    std::string summary;
  };

  /// A factory with every built-in constructor, improver and exact solver registered.
  [[nodiscard]] static SolverFactory withBuiltins();

  void addConstructor(std::string name, std::string summary, ConstructorMaker make);
  void addImprover(std::string name, std::string summary, ImproverMaker make);
  void addSolver(std::string name, std::string summary, SolverMaker make);

  /// Throws UnknownAlgorithmError if any component of `spec` is not registered.
  [[nodiscard]] std::unique_ptr<Solver> create(std::string_view spec) const;

  [[nodiscard]] std::vector<Description> constructors() const;
  [[nodiscard]] std::vector<Description> improvers() const;
  [[nodiscard]] std::vector<Description> solvers() const;

 private:
  template <typename Maker>
  struct Entry {
    Description description;
    Maker make;
  };

  template <typename Maker>
  [[nodiscard]] static const Entry<Maker>* find(const std::vector<Entry<Maker>>& entries,
                                                std::string_view name);
  template <typename Maker>
  [[nodiscard]] static std::vector<Description> describe(const std::vector<Entry<Maker>>& entries);

  std::vector<Entry<ConstructorMaker>> constructors_;
  std::vector<Entry<ImproverMaker>> improvers_;
  std::vector<Entry<SolverMaker>> solvers_;
};

}  // namespace tsp
