# RefIMP

RefIMP is a small imperative language that extends IMP with **immutable lexical
bindings** and **dynamically allocated integer references**. Names never change
once bound; all mutation goes through heap cells:

```
program(m, n) {
    let p = new(m);     // allocate a cell holding m; p names it
    let q = p;          // q is an alias: the same cell, not a copy
    q := !q + n;        // read the cell with !, write it with :=
    return !p;          // m + n, because p and q share one cell
}
```

The interpreter is written in C++17 (standard library only). It runs a program
in four phases: **lexer → recursive-descent parser → static type checker →
big-step AST interpreter**. Types are inferred, so programs need no
annotations, and every program is type checked before any of it runs.

The full language definition (grammar, operational semantics and typing
rules) is in [`docs/specification.md`](docs/specification.md).

## Build and test

Requires a C++17 compiler (tested with g++ 15) and bash.

```sh
g++ -std=c++17 -Wall -Wextra -pedantic -O2 src/main.cpp -o refimp-ast
bash test.sh
```

`test.sh` compiles everything in a temporary directory and runs the regression
suite: lexer and interpreter-state unit tests, the example programs, static
type errors, scope/aliasing behaviour, arithmetic at the 64-bit limits, syntax
errors and command-line errors. It prints one line per group and stops at the
first failure.

## Running programs

```sh
./refimp-ast FILE [INPUT ...]
```

Each `INPUT` is a natural number written in decimal digits and is bound, in
order, to the program's parameters. The number of inputs must match the number
of parameters. The program's `return` value is printed on standard output.

| Example | Computes | Command | Output |
|---|---|---|---|
| `examples/add.refimp` | m + n | `./refimp-ast examples/add.refimp 5 7` | `12` |
| `examples/half.refimp` | ⌊n/2⌋ | `./refimp-ast examples/half.refimp 7` | `3` |
| `examples/factorial.refimp` | n! | `./refimp-ast examples/factorial.refimp 5` | `120` |
| `examples/fibonacci.refimp` | Fₙ (F₀ = 0, F₁ = 1) | `./refimp-ast examples/fibonacci.refimp 10` | `55` |
| `examples/alias.refimp` | m + n via an alias | `./refimp-ast examples/alias.refimp 5 7` | `12` |

`alias.refimp` is the distinctive example: it shows that two names can refer
to the same mutable cell.

To see the tokens the lexer produces (kind, lexeme and line:column):

```sh
./refimp-ast --tokens examples/alias.refimp
```

## Errors

Any error prints `RefIMP error: ...` on standard error, prints no result and
exits with a non-zero status. There are four kinds:

- **Lexical/syntax errors** give a line and column, e.g.
  `syntax error at 1:19: expected Semicolon, found RParen`.
- **Type errors** are found before execution, including in branches and loop
  bodies that would never run, e.g.
  `type error: the target of := must have type Ref Int, but 'x' has type Int`.
  The AST does not record source positions, so type errors quote the
  offending expression instead of a line number.
- **Runtime errors**: integer overflow.
- **Input errors**: missing file, wrong number of inputs, or an input that is
  not a natural number.

## Language summary

- `let x = e;` binds x to the value of e in the current block. Bindings are
  immutable; an inner block may shadow an outer name, but a name cannot be
  declared twice in the same block.
- `new(e)` allocates a cell holding integer e and returns a reference to it;
  `!e` reads a cell; `e1 := e2;` writes integer e2 into the cell e1 refers to.
- `if (e) { ... } else { ... }` (the `else` is required), `while (e) { ... }`,
  `{ ... }` blocks and `skip;`.
- Integer `+ - *`, unary `-`, and integer comparisons `<=` and `==`. Booleans
  are `true` and `false`. Types are `Int`, `Bool` and `Ref Int`.
- A program is `program(x1, ..., xm) { statements return e; }`; parameters are
  Int and the result must be Int.

## Limitations

- Integers are signed 64-bit. Arithmetic is checked, so overflow is reported
  as an error instead of wrapping. Inputs must lie in 0 … 2⁶³−1; results may
  be negative.
- `fibonacci.refimp` computes one Fibonacci number beyond the one it returns,
  so `fibonacci 92` overflows even though F₉₂ fits; it works up to n = 91.
  `factorial` works up to n = 20.
- Cells are never freed (there is no garbage collector); they live until the
  program ends. Long-running loops that allocate can exhaust memory.
- A well-typed program can still overflow or loop forever: the type checker
  does not prove termination or rule out overflow.
- The names `add`, `half`, `factorial`, `fibonacci` and `alias` (without an
  extension) select built-in hand-constructed ASTs of the examples. They are
  kept for regression testing; for normal use, pass a `.refimp` file path.

## Repository layout

```
src/lexer.hpp        tokens and the lexer
src/parser.hpp       recursive-descent parser producing the AST
src/ast.hpp          runtime values, State (environment + heap), AST nodes and eval/exec
src/typechecker.hpp  static type checker (typing context and inference)
src/main.cpp         command-line entry point and built-in demo ASTs
examples/            the five example programs
tests/               lexer and interpreter-state unit tests
test.sh              full regression suite
docs/                language specification
report/              historical v0.1 formative report (superseded)
```

The `report/` directory contains the v0.1 formative draft from November. It
describes an older design (type annotations, direct assignment, `*p`) and is
superseded by `docs/specification.md`.

AI assistance (ChatGPT and Claude) was used for design discussion,
implementation, testing and documentation. Details will be in the final
report.
