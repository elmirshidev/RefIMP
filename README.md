# RefIMP v0.2 — AST interpreter and lexer milestone

RefIMP extends IMP with immutable lexical bindings and mutable integer references. It uses ML-style `!p` to read and `p := e` to write, with inferred types planned. `skip` is a no-op. There is no direct variable reassignment, pointer arithmetic or manual freeing.

## Build and test

```sh
g++ -std=c++17 -Wall -Wextra -pedantic -O2 src/main.cpp -o refimp-ast
bash test.sh
./refimp-ast alias 5 7
./refimp-ast --tokens examples/alias.refimp
```

The first command builds the prototype; the alias demo returns 12. `--tokens` reads a source file and prints token kinds, lexemes and source positions. The five demo programs still execute manually constructed ASTs, **not parsed source files**. The parser and static type checker are not implemented yet. The lexer leaves integer conversion to the future parser. Runtime arithmetic uses checked signed 64-bit integers; overflow is an error. Heap cells persist until the execution ends. The Fibonacci demo may overflow on an intermediate value even if the requested result fits.

See `docs/specification.md` for the revised design. `report/` contains the historical v0.1 formative report, not the updated final report. `BEFORE_SUBMITTING.md` is also historical. AI assistance was used for design, implementation and documentation.
