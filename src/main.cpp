// RefIMP v0.2: lexer, parser, static type checker and AST interpreter.
// Build: g++ -std=c++17 -Wall -Wextra -pedantic -O2 src/main.cpp -o refimp-ast
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <limits>
#include <fstream>
#include <sstream>
#include "lexer.hpp"
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "ast.hpp"
#include "parser.hpp"
#include "typechecker.hpp"

Program add_program() {
    return {{"m", "n"}, {}, plus(V("m"), V("n"))};
}
E R(const std::string& name) { return node<Deref>(V(name)); }
S cell(const std::string& name, E e) { return node<Let>(name, node<New>(e)); }
S put(const std::string& name, E e) { return node<Write>(V(name), e); }
Program half_program() {
    return {{"n"}, {cell("result", I(0)), cell("remaining", V("n")),
        node<While>(le(I(2), R("remaining")), node<Block>(std::vector<S>{
            put("remaining", minus(R("remaining"), I(2))), put("result", plus(R("result"), I(1)))
        }))}, R("result")};
}
Program factorial_program() {
    return {{"n"}, {cell("result", I(1)), cell("i", I(1)),
        node<While>(le(R("i"), V("n")), node<Block>(std::vector<S>{
            put("result", times(R("result"), R("i"))), put("i", plus(R("i"), I(1)))
        }))}, R("result")};
}
Program fibonacci_program() {
    return {{"n"}, {cell("a", I(0)), cell("b", I(1)), cell("i", I(0)),
        node<While>(le(plus(R("i"), I(1)), V("n")), node<Block>(std::vector<S>{
            node<Let>("next", plus(R("a"), R("b"))), put("a", R("b")),
            put("b", V("next")), put("i", plus(R("i"), I(1)))
        }))}, R("a")};
}
Program alias_program() {
    return {{"m", "n"}, {
        node<Let>("p", node<New>(V("m"))),
        node<Let>("q", V("p")),
        node<Write>(V("q"), plus(node<Deref>(V("q")), V("n")))
    }, node<Deref>(V("p"))};
}

// Convert one command-line argument to a program input. Only plain decimal
// digits are accepted (no sign, spaces or other characters), so every input
// is a natural number; it must also fit in a signed 64-bit integer.
std::int64_t parseInput(const std::string& text) {
    if (!text.empty() && text[0] == '-') throw std::runtime_error("inputs must be natural numbers: " + text);
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
        throw std::runtime_error("input is not a natural number: '" + text + "'");
    try {
        return std::stoll(text);
    } catch (const std::out_of_range&) {
        throw std::runtime_error("input is too large for a signed 64-bit integer: " + text);
    }
}

// The single entry point for execution, used by both source files and the
// named legacy demos. Type checking happens first, so an ill-typed program
// is rejected before any statement runs or any heap cell is allocated.
std::int64_t run(const Program& program, const std::vector<std::int64_t>& args) {
    checkProgram(program);
    if (program.inputs.size() != args.size())
        throw std::runtime_error("wrong number of inputs: expected " + std::to_string(program.inputs.size()) +
                                 ", got " + std::to_string(args.size()));
    State state;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] < 0) throw std::runtime_error("inputs must be natural numbers");
        state.declare(program.inputs[i], args[i]);
    }
    for (const auto& stmt : program.body) stmt->exec(state);
    return integer(program.result->eval(state));
}

int main(int argc, char** argv) {
    try {
        if (argc < 2) throw std::runtime_error("usage: refimp-ast FILE [natural-number inputs] (or --tokens FILE)");
        std::string selection = argv[1];
        if (selection == "--tokens") {
            if (argc != 3) throw std::runtime_error("usage: refimp-ast --tokens FILE");
            std::ifstream in(argv[2]);
            if (!in) throw std::runtime_error("cannot open source file");
            std::ostringstream buffer; buffer << in.rdbuf();
            for (const auto& t : lex(buffer.str())) {
                std::cout << t.line << ':' << t.column << ' ' << token_name(t.kind);
                if (!t.text.empty()) std::cout << '(' << t.text << ')';
                std::cout << '\n';
            }
            return 0;
        }
        Program program;
        if (selection == "add") program = add_program();
        else if (selection == "half") program = half_program();
        else if (selection == "factorial") program = factorial_program();
        else if (selection == "fibonacci") program = fibonacci_program();
        else if (selection == "alias") program = alias_program();
        else {
            // Normal execution: read source, tokenize it, then build its AST.
            std::ifstream in(selection);
            if (!in) throw std::runtime_error("cannot open source file: " + selection);
            std::ostringstream buffer;
            buffer << in.rdbuf();
            program = Parser(lex(buffer.str())).parseProgram();
        }
        std::vector<std::int64_t> args;
        for (int i = 2; i < argc; ++i) args.push_back(parseInput(argv[i]));
        std::cout << run(program, args) << '\n';
    } catch (const std::exception& ex) {
        std::cerr << "RefIMP error: " << ex.what() << '\n';
        return EXIT_FAILURE;
    }
}
