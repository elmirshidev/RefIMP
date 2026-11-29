#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
g++ -std=c++17 -Wall -Wextra -pedantic -O2 src/main.cpp -o "$build/refimp-ast"
g++ -std=c++17 -Wall -Wextra -pedantic -O2 tests/lexer.cpp -o "$build/test-lexer"
g++ -std=c++17 -Wall -Wextra -pedantic -O2 tests/interpreter.cpp -o "$build/test-interpreter"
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
"$build/test-interpreter"
# Exercise the complete source-to-result pipeline, not just manual ASTs.
[[ $("$a" examples/add.refimp 8 11) == 19 ]]
[[ $("$a" examples/half.refimp 7) == 3 ]]
[[ $("$a" examples/factorial.refimp 5) == 120 ]]
[[ $("$a" examples/fibonacci.refimp 8) == 21 ]]
[[ $("$a" examples/alias.refimp 5 7) == 12 ]]
# check_source SOURCE EXPECTED [INPUTS...]: the program must print EXPECTED.
check_source() {
    local source=$1 expected=$2; shift 2
    printf '%s\n' "$source" > "$build/test.refimp"
    local actual
    actual=$("$a" "$build/test.refimp" "$@" 2>&1) || true
    if [[ $actual != "$expected" ]]; then
        echo "Failed: $source (expected '$expected', got '$actual')" >&2; exit 1
    fi
}
# reject_source SOURCE MESSAGE [INPUTS...]: the program must fail with MESSAGE.
# The timeout turns an accidental infinite loop into a test failure.
reject_source() {
    local source=$1 message=$2; shift 2
    printf '%s\n' "$source" > "$build/test.refimp"
    if timeout 10 "$a" "$build/test.refimp" "$@" >"$build/out" 2>&1; then
        echo "Unexpected success: $source" >&2; exit 1
    fi
    if ! grep -qF -- "$message" "$build/out"; then
        echo "Wrong error for: $source" >&2
        echo "  expected: $message" >&2
        echo "  got:      $(cat "$build/out")" >&2; exit 1
    fi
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
reject_source 'program(){let x=1; x:=2; return x;}' 'type error: the target of := must have type Ref Int'
reject_source 'program(){return --9223372036854775808;}' 'integer overflow'
echo 'All 23 source execution and rejection checks passed.'

# ---------------------------------------------------------------------------
# Static type checking. Every reject_source below must fail with a *type*
# error, even when the bad code is never executed.
# ---------------------------------------------------------------------------
# Well-typed programs still run normally.
check_source 'program(){let x=5; let p=new(x); let b=true; if(b){p:=6;}else{skip;} return !p;}' 6
check_source 'program(){let p=new(5); let q=p; q:=!q+7; return !p;}' 12
check_source 'program(){let x=5; {let x=x+1; skip;} return x;}' 5
check_source 'program(){let x=5; {let x=true; if(x){skip;}else{skip;}} return x;}' 5
check_source 'program(){let p=new(1); if(true){let a=new(2); p:=!a;}else{let a=true;} return !p;}' 2
check_source 'program(){new(1):=2; return !new(3);}' 3
check_source 'program(){let p=new(0); while(!p<=2){let p2=p; p2:=!p2+1;} return !p;}' 3
check_source 'program(){return 0;}' 0
check_source 'program(n){let p=new(n); {let n=true; skip;} return !p+n;}' 10 5
# Writes need a Ref Int target and an Int value.
reject_source 'program(){let x=5; x:=6; return x;}' "the target of := must have type Ref Int, but 'x' has type Int"
reject_source 'program(){let p=new(5); p:=true; return !p;}' "the value assigned by := must have type Int, but 'true' has type Bool"
reject_source 'program(){let p=new(5); let q=new(6); p:=q; return !p;}' "the value assigned by := must have type Int, but 'q' has type Ref Int"
# Reading, allocation and operators.
reject_source 'program(){return !5;}' "the operand of ! must have type Ref Int, but '5' has type Int"
reject_source 'program(){let p=new(true); return 0;}' "the initializer of new must have type Int, but 'true' has type Bool"
reject_source 'program(){let p=new(new(1)); return 0;}' "the initializer of new must have type Int, but 'new(1)' has type Ref Int"
reject_source 'program(){return true+1;}' "the left operand of + must have type Int, but 'true' has type Bool"
reject_source 'program(){let p=new(1); return p+1;}' "the left operand of + must have type Int, but 'p' has type Ref Int"
reject_source 'program(){if(true==false){skip;}else{skip;} return 0;}' 'the left operand of == must have type Int'
reject_source 'program(){let p=new(1); if(p==p){skip;}else{skip;} return 0;}' "the left operand of == must have type Int, but 'p' has type Ref Int"
reject_source 'program(){let b=1<=2; return b*3;}' "the left operand of * must have type Int, but 'b' has type Bool"
# Conditions must be Bool.
reject_source 'program(){if(1){skip;}else{skip;} return 0;}' "the condition of if must have type Bool, but '1' has type Int"
reject_source 'program(){while(new(1)){skip;} return 0;}' "the condition of while must have type Bool, but 'new(1)' has type Ref Int"
# Code that never runs is still checked.
reject_source 'program(){if(true){skip;}else{let bad=new(false);} return 1;}' 'the initializer of new must have type Int'
reject_source 'program(){while(false){let bad=!0;} return 1;}' "the operand of ! must have type Ref Int, but '0' has type Int"
reject_source 'program(){let p=new(1); if(false){p:=true;}else{skip;} return !p;}' 'the value assigned by := must have type Int'
# Checking happens before execution: no overflow and no infinite loop first.
reject_source 'program(){let x=9223372036854775807+1; return true;}' 'type error: the program result'
reject_source 'program(){while(true){skip;} return true;}' 'type error: the program result'
# The result must be an Int.
reject_source 'program(){return true;}' "the program result must have type Int, but 'true' has type Bool"
reject_source 'program(){return new(1);}' "the program result must have type Int, but 'new(1)' has type Ref Int"
# Names: unbound, duplicates and scope.
reject_source 'program(){return missing;}' 'type error: unbound variable: missing'
reject_source 'program(){let x=x; return 0;}' 'type error: unbound variable: x'
reject_source 'program(){let x=1; let x=2; return x;}' 'type error: duplicate declaration: x'
reject_source 'program(n){let n=1; return n;}' 'type error: duplicate declaration: n' 5
reject_source 'program(n,n){return n;}' 'type error: duplicate parameter: n' 1 2
reject_source 'program(){{let x=1;} return x;}' 'type error: unbound variable: x'
reject_source 'program(){if(true){let x=1;}else{skip;} return x;}' 'type error: unbound variable: x'
reject_source 'program(){while(false){let x=1;} return x;}' 'type error: unbound variable: x'
# Well-typed does not mean overflow-free: this fails at run time instead.
reject_source 'program(){let p=new(9223372036854775807); p:=!p+1; return !p;}' 'integer overflow'
echo 'All 38 static type checking checks passed.'

# ---------------------------------------------------------------------------
# Required example programs from source, with several inputs each.
# ---------------------------------------------------------------------------
# check_run EXPECTED ARGS...: run the interpreter directly with ARGS.
check_run() {
    local expected=$1; shift
    local actual
    actual=$("$a" "$@" 2>&1) || true
    if [[ $actual != "$expected" ]]; then
        echo "Failed: refimp-ast $* (expected '$expected', got '$actual')" >&2; exit 1
    fi
}
# reject_run MESSAGE ARGS...: the interpreter must fail with MESSAGE and print no result.
reject_run() {
    local message=$1; shift
    if "$a" "$@" >"$build/stdout" 2>"$build/out"; then
        echo "Unexpected success: refimp-ast $*" >&2; exit 1
    fi
    if [[ -s $build/stdout ]] || ! grep -qF -- "$message" "$build/out"; then
        echo "Wrong failure for: refimp-ast $*" >&2
        echo "  expected: $message" >&2
        echo "  got:      $(cat "$build/out")" >&2; exit 1
    fi
}
check_run 0 examples/add.refimp 0 0
check_run 12 examples/add.refimp 5 7
check_run 19 examples/add.refimp 8 11
check_run 0 examples/half.refimp 0
check_run 0 examples/half.refimp 1
check_run 1 examples/half.refimp 2
check_run 3 examples/half.refimp 7
check_run 6 examples/half.refimp 12
check_run 1 examples/factorial.refimp 0
check_run 1 examples/factorial.refimp 1
check_run 120 examples/factorial.refimp 5
check_run 3628800 examples/factorial.refimp 10
check_run 2432902008176640000 examples/factorial.refimp 20
reject_run 'integer overflow' examples/factorial.refimp 21
check_run 0 examples/fibonacci.refimp 0
check_run 1 examples/fibonacci.refimp 1
check_run 1 examples/fibonacci.refimp 2
check_run 21 examples/fibonacci.refimp 8
check_run 55 examples/fibonacci.refimp 10
check_run 4660046610375530309 examples/fibonacci.refimp 91
# Documented limitation: F92 fits in 64 bits, but the loop's last step computes F93.
reject_run 'integer overflow' examples/fibonacci.refimp 92
check_run 12 examples/alias.refimp 5 7
check_run 0 examples/alias.refimp 0 0
check_run 11 examples/alias.refimp 2 9
echo 'All 24 example program checks passed.'

# ---------------------------------------------------------------------------
# References, aliasing and scope.
# ---------------------------------------------------------------------------
# Aliasing: q is the same cell as p. Copying: q is a new cell holding p's value.
check_source 'program(){let p=new(5); let q=p; q:=10; return !p;}' 10
check_source 'program(){let p=new(5); let q=new(!p); q:=10; return !p;}' 5
check_source 'program(){let p=new(1); let q=p; let r=q; r:=!r+1; q:=!q+1; return !p;}' 3
# A block can write to an outer cell; the write survives the end of the block.
check_source 'program(){let p=new(1); {p:=2; {p:=!p+3;}} return !p;}' 5
# Copying a reference into a block-local name still reaches the same cell.
check_source 'program(){let p=new(1); {let local=p; local:=42;} return !p;}' 42
# An Int let is a snapshot of the value at that moment, not a reference.
check_source 'program(){let p=new(1); let v=!p; p:=100; return v;}' 1
# Each loop iteration gets a fresh frame, so the same let runs repeatedly.
check_source 'program(){let total=new(0); let i=new(0); while(!i<=4){let sq=!i*!i; total:=!total+sq; i:=!i+1;} return !total;}' 30
# Zero-iteration loop, empty blocks and skip.
check_source 'program(){let p=new(7); while(1<=0){p:=0;} {} {{}} skip; return !p;}' 7
# Effectful expressions: allocation inside other expressions.
check_source 'program(){return !new(3) + !new(4);}' 7
check_source 'program(){let p=new(1); new(!p):=5; return !p;}' 1
echo 'All 10 reference and scope checks passed.'

# ---------------------------------------------------------------------------
# Arithmetic at the signed 64-bit limits.
# ---------------------------------------------------------------------------
check_source 'program(){return 9223372036854775807 + 0;}' 9223372036854775807
reject_source 'program(){return 9223372036854775807 + 1;}' 'integer overflow'
check_source 'program(){return -9223372036854775807 - 1;}' -9223372036854775808
reject_source 'program(){return -9223372036854775808 - 1;}' 'integer overflow'
reject_source 'program(){return 0 - -9223372036854775808;}' 'integer overflow'
check_source 'program(){return 3037000499 * 3037000499;}' 9223372030926249001
reject_source 'program(){return 3037000500 * 3037000500;}' 'integer overflow'
check_source 'program(){return -3 * -4;}' 12
check_source 'program(){return 0 * -9223372036854775808;}' 0
reject_source 'program(){return -9223372036854775808 * -1;}' 'integer overflow'
reject_source 'program(){return -1 * -9223372036854775808;}' 'integer overflow'
check_source 'program(){return -0009223372036854775808;}' -9223372036854775808
check_source 'program(){return 00009223372036854775807;}' 9223372036854775807
check_source 'program(){return --5;}' 5
echo 'All 14 arithmetic limit checks passed.'

# ---------------------------------------------------------------------------
# Lexical and syntax errors: rejected with a position, never executed.
# ---------------------------------------------------------------------------
reject_source '' 'syntax error at 2:1: expected Program'
reject_source 'program(){let if=1; return 0;}' 'expected Identifier, found If'
reject_source 'program(){return (1;}' 'expected RParen'
reject_source 'program(){return 1);}' 'expected Semicolon, found RParen'
reject_source 'program(){return 1;' 'expected RBrace, found End'
reject_source 'program(){ {return 1;} }' 'return is only allowed once, at the end of the program'
reject_source 'program(){ while(true){return 1;} return 0;}' 'return is only allowed once'
reject_source 'program(n,){return n;}' 'expected Identifier, found RParen' 1
reject_source 'program(){let p=new(1); p 5; return 0;}' 'expected Assign, found Integer'
reject_source 'program(){5; return 0;}' 'expected Assign, found Semicolon'
reject_source 'program(){let x=new(1); x = 5; return 0;}' "'=' is only used in let"
reject_source 'program(){return !new();}' 'expected an expression'
reject_source 'program(){let x: Int = 5; return x;}' "unexpected character ':'"
reject_source 'program(){let p=new(1); return *p;}' 'expected an expression'
reject_source 'program(){return 1<2;}' "unexpected character '<'"
reject_source 'program(){return 4/2;}' "unexpected character '/'"
reject_source 'program(){return 1!=2;}' 'expected Semicolon, found Deref'
reject_source 'program(){return 1;} // fine
@' "lexical error at 2:1: unexpected character '@'"
echo 'All 18 lexical and syntax error checks passed.'

# ---------------------------------------------------------------------------
# Command-line errors: non-zero exit, message on stderr, no result printed.
# ---------------------------------------------------------------------------
printf 'program(n){return n;}\n' > "$build/id.refimp"
check_run 9223372036854775807 "$build/id.refimp" 9223372036854775807
reject_run 'usage: refimp-ast FILE'
reject_run 'cannot open source file: no-such-file.refimp' no-such-file.refimp
reject_run 'usage: refimp-ast --tokens FILE' --tokens
reject_run 'wrong number of inputs: expected 1, got 0' "$build/id.refimp"
reject_run 'wrong number of inputs: expected 1, got 2' "$build/id.refimp" 1 2
reject_run 'wrong number of inputs: expected 2, got 1' add 1
reject_run 'inputs must be natural numbers: -3' "$build/id.refimp" -3
reject_run "input is not a natural number: 'abc'" "$build/id.refimp" abc
reject_run "input is not a natural number: '5x'" "$build/id.refimp" 5x
reject_run "input is not a natural number: '+5'" "$build/id.refimp" +5
reject_run "input is not a natural number: ' 5'" "$build/id.refimp" ' 5'
reject_run "input is not a natural number: ''" "$build/id.refimp" ''
reject_run 'input is too large for a signed 64-bit integer' "$build/id.refimp" 9223372036854775808
echo 'All 14 command-line checks passed.'
