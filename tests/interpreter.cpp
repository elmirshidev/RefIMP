// State-level interpreter tests.
//
// Source programs cannot observe heap addresses or the number of scope
// frames, so these tests parse a program, execute it on a State directly,
// and then inspect that State. They check details of the big-step rules:
// fresh allocation, left-to-right evaluation, heap threading through a false
// condition, scope pop without freeing, and reuse of one AST with new inputs.
#include "../src/parser.hpp"
#include "../src/typechecker.hpp"
#include <cassert>
#include <iostream>

static Program parse(const std::string& source) { return Parser(lex(source)).parseProgram(); }

// Execute only the program body on `state` (not the final return).
// Unlike run() in main.cpp this does not call the type checker, so one test
// below can reach the runtime's defensive checks; all other programs here
// are well typed.
static void execBody(const Program& program, State& state) {
    for (const auto& stmt : program.body) stmt->exec(state);
}

int main() {
    // NEW: allocation picks fresh, increasing locations; cells hold their values.
    {
        State s;
        execBody(parse("program(){ let p=new(5); let q=new(9); let r=p; return 0; }"), s);
        assert(s.heap.size() == 2);                // `let r=p` aliases, it does not allocate
        assert(s.heap.at(0) == 5 && s.heap.at(1) == 9);
        assert(std::get<Ref>(s.lookup("p")).address == 0);
        assert(std::get<Ref>(s.lookup("r")).address == 0);  // same location as p
    }

    // BIN: the left operand is evaluated first, so it allocates location 0.
    {
        State s;
        auto program = parse("program(){ return !new(1) + !new(2); }");
        assert(std::get<std::int64_t>(program.result->eval(s)) == 3);
        assert(s.heap.at(0) == 1 && s.heap.at(1) == 2);
    }

    // WRITE: the target is evaluated before the right-hand side.
    // Left-to-right gives target = cell 0 and rhs reads cell 1 (value 2).
    {
        State s;
        execBody(parse("program(){ new(1) := !new(2) + 10; return 0; }"), s);
        assert(s.heap.at(0) == 12 && s.heap.at(1) == 2);
    }

    // WHILE-F: a false condition still keeps the heap it produced.
    {
        State s;
        execBody(parse("program(){ while(!new(1) == 0){ skip; } return 0; }"), s);
        assert(s.heap.size() == 1 && s.heap.at(0) == 1);
    }

    // BLOCK: the frame is popped at the end, but its cells stay allocated.
    {
        State s;
        execBody(parse("program(){ let p=new(5); { let p=new(9); p:=10; } return 0; }"), s);
        assert(s.scopes.size() == 1);              // back to the outer frame only
        assert(s.heap.size() == 2);                // inner cell unreachable but not freed
        assert(s.heap.at(0) == 5 && s.heap.at(1) == 10);
        assert(std::get<Ref>(s.lookup("p")).address == 0);  // outer p visible again
    }

    // Exception safety: a runtime error inside nested blocks still pops their
    // frames. This program is ill-typed, so we skip the checker on purpose to
    // reach the runtime guard in Deref.
    {
        State s;
        auto program = parse("program(){ { let x=1; { let y=!x; } } return 0; }");
        bool failed = false;
        try { execBody(program, s); }
        catch (const std::runtime_error&) { failed = true; }
        assert(failed);
        assert(s.scopes.size() == 1);
    }
    // ...and the static checker rejects that same program before execution.
    {
        bool rejected = false;
        try { checkProgram(parse("program(){ { let x=1; { let y=!x; } } return 0; }")); }
        catch (const std::runtime_error&) { rejected = true; }
        assert(rejected);
    }

    // One AST, two runs: each run uses a fresh State, so nothing leaks between them.
    {
        auto program = parse("program(n){ let p=new(n); p:=!p*2; return !p; }");
        for (std::int64_t n : {3, 20}) {
            State s;
            s.declare("n", n);
            execBody(program, s);
            assert(s.heap.size() == 1 && s.next_address == 1);
            assert(std::get<std::int64_t>(program.result->eval(s)) == 2 * n);
        }
    }

    std::cout << "Interpreter state checks passed.\n";
}
