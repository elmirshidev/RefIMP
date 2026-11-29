# RefIMP v0.2 — lexer, parser, static type checker and AST interpreter

RefIMP extends IMP with immutable lexical bindings and mutable integer references. It uses ML-style `!p` to read and `p := e` to write, with statically inferred types (no annotations needed). `skip` is a no-op. There is no direct variable reassignment, pointer arithmetic or manual freeing.

## Build and test

```sh
g++ -std=c++17 -Wall -Wextra -pedantic -O2 src/main.cpp -o refimp-ast
bash test.sh
./refimp-ast examples/alias.refimp 5 7
./refimp-ast --tokens examples/alias.refimp
```

The first command builds the prototype; the alias demo returns 12. `--tokens` reads a source file and prints token kinds, lexemes and source positions. Source files now run through lexing, recursive-descent parsing and AST evaluation. The original named demos remain available for regression testing. Every program is statically type checked (`src/typechecker.hpp`) before it runs, including branches and loop bodies that would never execute; type errors are reported as `RefIMP error: type error: ...`. The parser converts decimal literals to signed 64-bit integers, accepting the minimum signed value directly after unary minus. Runtime arithmetic uses checked signed 64-bit integers; overflow is an error. Heap cells persist until the execution ends. The Fibonacci demo may overflow on an intermediate value even if the requested result fits.

See `docs/specification.md` for the revised design. `report/` contains the historical v0.1 formative report, not the updated final report. `BEFORE_SUBMITTING.md` is also historical. AI assistance was used for design, implementation and documentation; review and accurately disclose its use before submission.
