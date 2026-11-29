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
# Exercise the complete source-to-result pipeline, not just manual ASTs.
[[ $("$a" examples/add.refimp 8 11) == 19 ]]
[[ $("$a" examples/half.refimp 7) == 3 ]]
[[ $("$a" examples/factorial.refimp 5) == 120 ]]
[[ $("$a" examples/fibonacci.refimp 8) == 21 ]]
[[ $("$a" examples/alias.refimp 5 7) == 12 ]]
check_source() {
    printf '%s\n' "$1" > "$build/test.refimp"
    [[ $("$a" "$build/test.refimp") == "$2" ]]
}
reject_source() {
    printf '%s\n' "$1" > "$build/test.refimp"
    if "$a" "$build/test.refimp" >"$build/out" 2>&1; then
        echo "Unexpected success: $1" >&2; exit 1
    fi
    grep -q "$2" "$build/out"
}
check_source 'program(){return 2+3*4;}' 14
check_source 'program(){return (2+3)*4;}' 20
check_source 'program(){return 10-3-2;}' 5
check_source 'program(){return -2*3;}' -6
check_source 'program(){return -9223372036854775808;}' -9223372036854775808
check_source 'program(){let p=new(5); {let p=new(9); p:=10;} return !p;}' 5
check_source 'program(){let p=new(5); if(true){p:=7;}else{skip;} return !p;}' 7
check_source 'program(){let p=new(5); if(false){p:=7;}else{skip;} return !p;}' 5
check_source 'program(){let p=new(3); while(false){p:=0;} {} return !p;}' 3
check_source 'program(){new(1):=2; return !new(3);}' 3
reject_source 'program(){return 1}' 'syntax error at'
reject_source 'program(){return 1<=2<=3;}' 'chained comparisons'
reject_source 'program(){return 9223372036854775808;}' 'integer literal out of range'
reject_source 'program(){return 1;} skip;' 'expected End'
reject_source 'program(){skip;}' 'expected final return'
reject_source 'program(){if(true){skip;} return 1;}' 'expected Else'
reject_source 'program(){let x=1; x:=2; return x;}' 'expected a Ref Int value'
reject_source 'program(){return --9223372036854775808;}' 'integer overflow'
echo 'All 23 source execution and rejection checks passed.'
