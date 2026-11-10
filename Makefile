# Convenience wrapper around the CMake presets. The build itself is defined in CMakeLists.txt.
JOBS ?= $(shell nproc 2>/dev/null || echo 4)

.PHONY: all release debug asan test test-asan bench format lint clean

all: release

release:
	cmake --preset release
	cmake --build --preset release -j $(JOBS)

debug:
	cmake --preset debug
	cmake --build --preset debug -j $(JOBS)

asan:
	cmake --preset asan
	cmake --build --preset asan -j $(JOBS)

test: release
	ctest --preset release

test-asan: asan
	ctest --preset asan

bench: release
	./build/release/benchmarks/tsp_benchmarks --benchmark_counters_tabular=true

SOURCES = $(shell find include src apps tests benchmarks -name '*.cpp' -o -name '*.hpp')

format:
	clang-format -i $(SOURCES)

lint: release
	clang-format --dry-run -Werror $(SOURCES)
	clang-tidy -p build/release --quiet src/*.cpp apps/*.cpp apps/cli/*.cpp

clean:
	rm -rf build
