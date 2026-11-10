#!/usr/bin/env python3
"""End-to-end checks for the zoo binary, registered with CTest by CMakeLists.txt.

Subcommands:
  golden  run one mode on one input and compare with the expected output file
  error   run with given arguments and expect exit code 1 and an exact stderr line
  svg     run with --svg and check the file is well-formed SVG with one marker per vertex

Comparison rules for `golden`:
  MST      cost must match exactly (2 decimals); the edge set must equal the expected set when the
           default algorithm (Prim, which breaks ties like the original) is used; any algorithm
           must print a spanning tree that respects the zone rules and sums to the printed cost.
  OPTTSP   cost must match exactly; the tour must be a valid permutation starting at vertex 0
           whose length equals the printed cost.
  FASTTSP  the tour must be valid, its length must equal the printed cost, and the cost must not
           exceed the expected (original implementation's) cost.
"""

import argparse
import math
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ElementTree
from pathlib import Path

COST_TOLERANCE = 0.005  # Half a unit in the last printed decimal.


class CheckFailure(Exception):
    pass


def check(condition, message):
    if not condition:
        raise CheckFailure(message)


def read_points(path):
    tokens = Path(path).read_text().split()
    count = int(tokens[0])
    values = [int(token) for token in tokens[1 : 1 + 2 * count]]
    return [(values[2 * i], values[2 * i + 1]) for i in range(count)]


def zone(point):
    x, y = point
    if (x == 0 and y <= 0) or (x < 0 and y == 0):
        return "border"
    if x < 0 and y < 0:
        return "wild"
    return "safe"


def distance(a, b):
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2)


def run_zoo(zoo, args, input_path=None):
    stdin = Path(input_path).read_bytes() if input_path else b""
    completed = subprocess.run(
        [zoo, *args], input=stdin, capture_output=True, timeout=120, check=False
    )
    return completed.returncode, completed.stdout.decode(), completed.stderr.decode()


def parse_cost(text, label):
    lines = text.splitlines()
    check(lines, f"{label}: output is empty")
    try:
        return lines[0].strip(), float(lines[0])
    except ValueError as error:
        raise CheckFailure(f"{label}: first line is not a cost: {lines[0]!r}") from error


def parse_edges(text):
    edges = []
    for line in text.splitlines()[1:]:
        if line.strip():
            u, v = (int(token) for token in line.split())
            edges.append((u, v))
    return edges


def parse_tour(text):
    lines = text.splitlines()
    return [int(token) for token in lines[1].split()] if len(lines) > 1 else []


def check_spanning_tree(points, edges, printed_cost):
    n = len(points)
    check(len(edges) == max(n - 1, 0), f"expected {max(n - 1, 0)} edges, got {len(edges)}")
    parent = list(range(n))

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    total = 0.0
    for u, v in edges:
        check(0 <= u < v < n, f"edge {u} {v} is not normalized or out of range")
        zones = {zone(points[u]), zone(points[v])}
        check(zones != {"wild", "safe"}, f"edge {u} {v} joins wild and safe directly")
        root_u, root_v = find(u), find(v)
        check(root_u != root_v, f"edge {u} {v} closes a cycle")
        parent[root_u] = root_v
        total += distance(points[u], points[v])
    check(abs(total - printed_cost) <= COST_TOLERANCE + 1e-9 * total,
          f"edges sum to {total:.4f} but printed cost is {printed_cost:.2f}")


def check_tour(points, tour, printed_cost):
    n = len(points)
    check(sorted(tour) == list(range(n)), f"tour is not a permutation of 0..{n - 1}: {tour[:20]}")
    if n:
        check(tour[0] == 0, "tour does not start at vertex 0")
    length = 0.0
    if n >= 2:
        length = sum(distance(points[tour[i]], points[tour[(i + 1) % n]]) for i in range(n))
    check(abs(length - printed_cost) <= COST_TOLERANCE + 1e-9 * length,
          f"tour length is {length:.4f} but printed cost is {printed_cost:.2f}")


def golden(options):
    points = read_points(options.input)
    expected_text = Path(options.expected).read_text()
    args = ["-m", options.mode] + (["-a", options.algorithm] if options.algorithm else [])
    code, out, err = run_zoo(options.zoo, args, options.input)
    check(code == 0, f"exit code {code}, stderr: {err.strip()}")
    check(err == "", f"unexpected stderr: {err.strip()}")

    cost_text, cost = parse_cost(out, "actual")
    expected_cost_text, expected_cost = parse_cost(expected_text, "expected")

    if options.mode == "MST":
        check(cost_text == expected_cost_text, f"cost {cost_text} != expected {expected_cost_text}")
        edges = parse_edges(out)
        check_spanning_tree(points, edges, cost)
        if not options.algorithm:
            expected_edges = {tuple(sorted(edge)) for edge in parse_edges(expected_text)}
            check(set(edges) == expected_edges, "edge set differs from the expected tree")
    elif options.mode == "OPTTSP":
        check(cost_text == expected_cost_text, f"cost {cost_text} != expected {expected_cost_text}")
        check_tour(points, parse_tour(out), cost)
    else:
        check_tour(points, parse_tour(out), cost)
        check(cost <= expected_cost + COST_TOLERANCE,
              f"cost {cost_text} exceeds the original heuristic's {expected_cost_text}")
    print(f"ok: {options.mode} cost {cost_text} (expected {expected_cost_text})")


def error(options):
    code, out, err = run_zoo(options.zoo, options.args, options.input)
    check(code == 1, f"exit code {code}, expected 1")
    check(err == options.stderr + "\n", f"stderr {err!r}, expected {options.stderr!r}")
    check(out == "", f"unexpected stdout: {out[:200]!r}")
    print(f"ok: {err.strip()}")


def svg(options):
    points = read_points(options.input)
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "drawing.svg"
        code, _, err = run_zoo(options.zoo, ["-m", options.mode, "--svg", str(path)], options.input)
        check(code == 0, f"exit code {code}, stderr: {err.strip()}")
        root = ElementTree.parse(path).getroot()
    check(root.tag.endswith("svg"), f"root element is {root.tag}")
    circles = [element for element in root.iter() if element.tag.endswith("circle")]
    lines = [element for element in root.iter() if element.tag.endswith("line")]
    polygons = [element for element in root.iter() if element.tag.endswith("polygon")]
    if options.mode == "MST":
        check(len(lines) == max(len(points) - 1, 0), f"{len(lines)} edges drawn")
        check(len(circles) == len(points) + 3, f"{len(circles)} circles for {len(points)} vertices")
    else:
        check(len(polygons) == 1, f"{len(polygons)} tour polygons drawn")
        check(len(circles) == len(points) + 1, f"{len(circles)} circles for {len(points)} vertices")
    print(f"ok: {len(circles)} circles, {len(lines)} lines, {len(polygons)} polygons")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)

    golden_parser = commands.add_parser("golden")
    golden_parser.add_argument("--zoo", required=True)
    golden_parser.add_argument("--input", required=True)
    golden_parser.add_argument("--mode", required=True, choices=["MST", "FASTTSP", "OPTTSP"])
    golden_parser.add_argument("--expected", required=True)
    golden_parser.add_argument("--algorithm")
    golden_parser.set_defaults(handler=golden)

    error_parser = commands.add_parser("error")
    error_parser.add_argument("--zoo", required=True)
    error_parser.add_argument("--input")
    error_parser.add_argument("--stderr", required=True)
    error_parser.add_argument("args", nargs=argparse.REMAINDER)
    error_parser.set_defaults(handler=error)

    svg_parser = commands.add_parser("svg")
    svg_parser.add_argument("--zoo", required=True)
    svg_parser.add_argument("--input", required=True)
    svg_parser.add_argument("--mode", required=True, choices=["MST", "FASTTSP", "OPTTSP"])
    svg_parser.set_defaults(handler=svg)

    options = parser.parse_args()
    if options.command == "error" and options.args[:1] == ["--"]:
        options.args = options.args[1:]
    try:
        options.handler(options)
    except CheckFailure as failure:
        print(f"FAIL: {failure}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
