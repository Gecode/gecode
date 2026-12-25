#!/usr/bin/env bash
# Run the examples that read instance files on tiny files, so that their
# embedded reader specs are parsed and used. Then run every example once to
# its first solution.
set -euo pipefail

bin_dir="${1:?usage: example-smoke.sh <bin-dir>}"
examples_list="$bin_dir/../examples/examples.txt"
[[ -s "$examples_list" ]] || { echo "missing or empty example list: $examples_list" >&2; exit 1; }
work_dir="$(mktemp -d)"
trap 'rm -rf "$work_dir"' EXIT

expect() {
  local pattern="$1"
  shift
  local out
  out="$("$@" 2>&1)" || { echo "$out"; echo "failed: $*"; exit 1; }
  if ! grep -q -- "$pattern" <<<"$out"; then
    echo "$out"
    echo "missing '$pattern' in output of: $*"
    exit 1
  fi
}

# Like expect, but the command must fail
expect_error() {
  local pattern="$1"
  shift
  local out
  if out="$("$@" 2>&1)"; then
    echo "$out"
    echo "unexpected success: $*"
    exit 1
  fi
  if ! grep -q -- "$pattern" <<<"$out"; then
    echo "$out"
    echo "missing '$pattern' in output of: $*"
    exit 1
  fi
}

cat > "$work_dir/sat.cnf" <<'EOF'
c x1 or x2, not x1
p cnf 2 2
1 2 0
-1 0
EOF
expect "solutions: *1" "$bin_dir/sat" "$work_dir/sat.cnf"

cat > "$work_dir/tsp.tsp" <<'EOF'
NAME : square
TYPE : TSP
DIMENSION : 4
EDGE_WEIGHT_TYPE : EUC_2D
NODE_COORD_SECTION
1 0 0
2 0 10
3 10 10
4 10 0
EOF
expect "Cost: 40" "$bin_dir/tsp" "$work_dir/tsp.tsp"

cat > "$work_dir/tsptw.txt" <<'EOF'
3
0 1 2
1 0 1
2 1 0
0 100
0 100
0 100
EOF
expect "Travel time: 4" "$bin_dir/tsptw" "$work_dir/tsptw.txt"

# The spec checks the time windows
cat > "$work_dir/tsptw-window.txt" <<'EOF'
2
0 1
1 0
0 10
5 4
EOF
expect_error "the time window of a node is invalid" "$bin_dir/tsptw" "$work_dir/tsptw-window.txt"

cat > "$work_dir/job-shop.txt" <<'EOF'
# two jobs on two machines
2 2
0 1 1 5
0 1 1 5
EOF
expect "makespan: 11" "$bin_dir/job-shop" -probes 0 "$work_dir/job-shop.txt"

# The first makespan bound is already optimal
printf '1 1\n0 1\n' > "$work_dir/job-shop-task.txt"
expect "makespan: 1" "$bin_dir/job-shop" "$work_dir/job-shop-task.txt"

# The spec checks that the machines exist
cat > "$work_dir/job-shop-machine.txt" <<'EOF'
2 2
0 3 2 2
1 2 0 1
EOF
expect_error "expected an int in 0..1, found '2'" "$bin_dir/job-shop" -probes 0 "$work_dir/job-shop-machine.txt"

cat > "$work_dir/sudoku.txt" <<'EOF'
# size=4 box=2x2
1...
..1.
.1..
...1
EOF
expect "solutions: *1" "$bin_dir/sudoku" "$work_dir/sudoku.txt"

cat > "$work_dir/nonogram.non" <<'EOF'
catalogue "smoke"
width 2
height 2
rows
2
1
columns
2
1
EOF
expect "solutions: *1" "$bin_dir/nonogram" "$work_dir/nonogram.non"

# Strict option parsing rejects unknown options and checks the model options
expect_error 'Unrecognised argument "-typo"' "$bin_dir/money" -typo
expect_error 'Unrecognised argument "-typo"' "$bin_dir/efpa" -typo
expect_error 'Unrecognised argument "-typo"' "$bin_dir/colored-matrix" -typo
expect_error "Invalid model compilation options" "$bin_dir/open-route" -model-disable-passes bogus

# Colors labelled from 1: no slab holds all three, so two slabs are needed
cat > "$work_dir/steel-mill.txt" <<'EOF'
1 10
3
3
3 1
3 2
3 3
EOF
expect "Total cost=11" "$bin_dir/steel-mill" -solutions 0 "$work_dir/steel-mill.txt" 3

# An order can fill the largest slab exactly
cat > "$work_dir/exact-fill.txt" <<'EOF'
1 10
1
1
10 1
EOF
expect "Total cost=0" "$bin_dir/steel-mill" -solutions 0 "$work_dir/exact-fill.txt" 1

# Five clues of one value cannot fit a 4x4 grid
cat > "$work_dir/sudoku-clues.txt" <<'EOF'
# size=4 box=2x2
11..
11..
1...
....
EOF
expect "solutions: *0" "$bin_dir/sudoku-advanced" "$work_dir/sudoku-clues.txt"
# The set models need set variables
if [[ -x "$bin_dir/crew" ]]; then
  expect "solutions: *0" "$bin_dir/sudoku-advanced" -model set "$work_dir/sudoku-clues.txt"
  expect "solutions: *0" "$bin_dir/sudoku-advanced" -model mixed "$work_dir/sudoku-clues.txt"
  # Two players cannot meet twice
  expect "solutions: *0" "$bin_dir/golf" -w 2 -g 1 -s 2 -propagation int
fi

# Each example solves its default instance, or a quick size where the
# default is slow. sat needs an instance file, and job-shop prints no number
# of solutions; both ran above.
first_solution() {
  local name="$1"
  shift
  expect "solutions: *[1-9]" "$bin_dir/$name" -solutions 1 "$@"
}

while IFS= read -r name; do
  case "$name" in
    sat | job-shop) ;;
    black-hole) first_solution "$name" 3 ;;
    magic-square) first_solution "$name" 5 ;;
    *) first_solution "$name" ;;
  esac
done < "$examples_list"
