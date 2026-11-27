#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
g++ -std=c++17 -Wall -Wextra -pedantic -O2 src/main.cpp -o "$build/refimp-ast"
g++ -std=c++17 -Wall -Wextra -pedantic -O2 tests/lexer.cpp -o "$build/test-lexer"
a="$build/refimp-ast"
[[ $("$a" add 8 11) == 19 ]]
[[ $("$a" half 0) == 0 ]]
[[ $("$a" half 7) == 3 ]]
[[ $("$a" half 12) == 6 ]]
[[ $("$a" factorial 0) == 1 ]]
[[ $("$a" factorial 5) == 120 ]]
[[ $("$a" fibonacci 0) == 0 ]]
[[ $("$a" fibonacci 1) == 1 ]]
[[ $("$a" fibonacci 8) == 21 ]]
[[ $("$a" alias 5 7) == 12 ]]
for f in examples/*.refimp; do "$a" --tokens "$f" >/dev/null; done
if "$a" factorial 21 >"$build/out" 2>&1; then exit 1; fi
grep -q 'integer overflow' "$build/out"
if "$a" add 9223372036854775807 1 >"$build/out" 2>&1; then exit 1; fi
grep -q 'integer overflow' "$build/out"
echo 'All 10 AST interpreter checks, 2 overflow checks and 5 example tokenizations passed.'
"$build/test-lexer"
