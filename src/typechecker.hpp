#pragma once
// RefIMP static type checker.
//
// This is a separate phase between parsing and execution:
//
//     source text --lex--> tokens --parse--> AST --checkProgram--> run
//
// It walks the AST using *types only*. It never calls eval() or exec(),
// never allocates heap cells and never runs a loop. Because of that it also
// inspects code that would never execute, such as an untaken if-branch or
// the body of `while (false) { ... }`.
//
// Each function implements one typing judgement from docs/specification.md:
//
//     Gamma |- e : T           infer(e, gamma)
//     Gamma |- s => Gamma'     checkStmt(s, gamma)
//     Gamma |- S =>* Gamma'    checkSequence(S, gamma)
//     |- P ok                  checkProgram(P)
//
// Every RefIMP expression has exactly one possible type, determined by its
// syntax and the types of the variables it mentions. So we can *compute*
// ("infer") types bottom-up: no annotations, type variables or unification.
#include <string>
#include <unordered_map>
#include <vector>
#include <stdexcept>
#include "ast.hpp"

// The three RefIMP types. These describe values; they are not values.
// (Compare the runtime Value variant in ast.hpp: int64_t / bool / Ref.)
enum class Type { Int, Bool, RefInt };

inline std::string typeName(Type t) {
    switch (t) {
        case Type::Int:    return "Int";
        case Type::Bool:   return "Bool";
        case Type::RefInt: return "Ref Int";
    }
    return "unknown type";
}

// All static errors share one prefix so they are easy to tell apart from
// syntax errors (parser) and runtime errors (interpreter).
[[noreturn]] inline void typeError(const std::string& message) {
    throw std::runtime_error("type error: " + message);
}

// Gamma, the typing context. It has the same shape as State::scopes (a stack
// of frames, innermost last), but maps names to *types* instead of values.
// It is a separate object: checking never touches the runtime State.
class TypeEnv {
    std::vector<std::unordered_map<std::string, Type>> frames{1};

public:
    // The nearest (innermost) binding wins, which gives lexical shadowing.
    Type lookup(const std::string& name) const {
        for (auto it = frames.rbegin(); it != frames.rend(); ++it) {
            auto found = it->find(name);
            if (found != it->end()) return found->second;
        }
        typeError("unbound variable: " + name);
    }

    bool inCurrentFrame(const std::string& name) const {
        return frames.back().count(name) != 0;
    }

    // Shadowing an outer binding is allowed; redeclaring in the same frame is not.
    void declare(const std::string& name, Type type) {
        if (inCurrentFrame(name)) typeError("duplicate declaration: " + name);
        frames.back().emplace(name, type);
    }

    void push() { frames.emplace_back(); }
    void pop() { frames.pop_back(); }
};

// ---------------------------------------------------------------------------
// Printing expressions for error messages
// ---------------------------------------------------------------------------
// AST nodes do not store source positions, so messages quote the offending
// expression instead. Binary expressions are fully parenthesised, and unary
// minus appears in its desugared form: `-x` is shown as `(0 - x)`.

inline const char* opSymbol(Op op) {
    switch (op) {
        case Op::Add: return "+";
        case Op::Sub: return "-";
        case Op::Mul: return "*";
        case Op::Le:  return "<=";
        case Op::Eq:  return "==";
    }
    return "?";
}

inline std::string show(const Expr& e) {
    if (auto n = dynamic_cast<const IntLit*>(&e)) return std::to_string(n->value);
    if (auto b = dynamic_cast<const BoolLit*>(&e)) return b->value ? "true" : "false";
    if (auto v = dynamic_cast<const Variable*>(&e)) return v->name;
    if (auto b = dynamic_cast<const Binary*>(&e))
        return "(" + show(*b->left) + " " + opSymbol(b->op) + " " + show(*b->right) + ")";
    if (auto n = dynamic_cast<const New*>(&e)) return "new(" + show(*n->initial) + ")";
    if (auto d = dynamic_cast<const Deref*>(&e)) return "!" + show(*d->pointer);
    return "<unknown expression>";
}

// Report a mismatch such as:
//   type error: the operand of ! must have type Ref Int, but '5' has type Int
inline void require(Type actual, Type expected, const std::string& where, const Expr& e) {
    if (actual != expected)
        typeError(where + " must have type " + typeName(expected) + ", but '" +
                  show(e) + "' has type " + typeName(actual));
}

// ---------------------------------------------------------------------------
// Expressions:  Gamma |- e : T
// ---------------------------------------------------------------------------
// We find out which concrete node `e` is with dynamic_cast: it returns a
// pointer to the derived class if `e` really is that class, else nullptr.
// Gamma is passed as const& because expressions never declare names.
inline Type infer(const Expr& e, const TypeEnv& gamma) {
    // T-INT, T-BOOL
    if (dynamic_cast<const IntLit*>(&e)) return Type::Int;
    if (dynamic_cast<const BoolLit*>(&e)) return Type::Bool;

    // T-VAR: the type recorded when the name was declared.
    if (auto v = dynamic_cast<const Variable*>(&e)) return gamma.lookup(v->name);

    // T-ARITH and T-COMPARE: every binary operator needs two Int operands.
    // This includes == : there is no Bool equality and no reference equality.
    if (auto b = dynamic_cast<const Binary*>(&e)) {
        const std::string op = opSymbol(b->op);
        require(infer(*b->left, gamma), Type::Int, "the left operand of " + op, *b->left);
        require(infer(*b->right, gamma), Type::Int, "the right operand of " + op, *b->right);
        const bool comparison = (b->op == Op::Le || b->op == Op::Eq);
        return comparison ? Type::Bool : Type::Int;
    }

    // T-NEW: cells hold integers only, so new(true) and new(new(1)) fail.
    if (auto n = dynamic_cast<const New*>(&e)) {
        require(infer(*n->initial, gamma), Type::Int, "the initializer of new", *n->initial);
        return Type::RefInt;
    }

    // T-READ: only a reference can be dereferenced, and reading gives an Int.
    if (auto d = dynamic_cast<const Deref*>(&e)) {
        require(infer(*d->pointer, gamma), Type::RefInt, "the operand of !", *d->pointer);
        return Type::Int;
    }

    typeError("internal error: unknown expression node");
}

// ---------------------------------------------------------------------------
// Statements:  Gamma |- s => Gamma'   and   Gamma |- S =>* Gamma'
// ---------------------------------------------------------------------------
// Gamma is passed by non-const reference: only `let` changes it (by adding a
// name to the innermost frame), and blocks push/pop frames around their body.
inline void checkStmt(const Stmt& s, TypeEnv& gamma);

// T-EMPTY / T-SEQ: check statements in order, threading Gamma through,
// so a later statement can see names declared by an earlier one.
inline void checkSequence(const std::vector<S>& statements, TypeEnv& gamma) {
    for (const auto& stmt : statements) checkStmt(*stmt, gamma);
}

inline void checkStmt(const Stmt& s, TypeEnv& gamma) {
    // T-LET: infer the initializer in the *old* Gamma, then declare the name.
    // So in `let x = x + 1;` the right-hand x must be an outer binding.
    if (auto decl = dynamic_cast<const Let*>(&s)) {
        Type t = infer(*decl->rhs, gamma);
        gamma.declare(decl->name, t);
        return;
    }

    // T-SKIP: nothing to check.
    if (dynamic_cast<const Skip*>(&s)) return;

    // T-WRITE: e1 := e2 needs a reference on the left and an Int on the right.
    // Gamma is unchanged: a write changes a heap cell, never a binding.
    // This is what rejects `let x = 5; x := 6;`.
    if (auto w = dynamic_cast<const Write*>(&s)) {
        require(infer(*w->pointer, gamma), Type::RefInt, "the target of :=", *w->pointer);
        require(infer(*w->rhs, gamma), Type::Int, "the value assigned by :=", *w->rhs);
        return;
    }

    // T-BLOCK: declarations inside the block go into a fresh frame, which is
    // removed afterwards, so they cannot escape. The pop on the error path
    // mirrors Block::exec in ast.hpp and keeps Gamma consistent.
    if (auto block = dynamic_cast<const Block*>(&s)) {
        gamma.push();
        try { checkSequence(block->statements, gamma); }
        catch (...) { gamma.pop(); throw; }
        gamma.pop();
        return;
    }

    // T-IF: the condition must be Bool, and BOTH branches are checked,
    // whichever one would run. Each branch is a Block, so each gets its own
    // frame and neither branch's declarations are visible afterwards.
    if (auto i = dynamic_cast<const If*>(&s)) {
        require(infer(*i->cond, gamma), Type::Bool, "the condition of if", *i->cond);
        checkStmt(*i->yes, gamma);
        checkStmt(*i->no, gamma);
        return;
    }

    // T-WHILE: the body is checked exactly once, even if the loop would run
    // zero times or forever. Types do not change between iterations, so
    // one check covers them all.
    if (auto loop = dynamic_cast<const While*>(&s)) {
        require(infer(*loop->cond, gamma), Type::Bool, "the condition of while", *loop->cond);
        checkStmt(*loop->body, gamma);
        return;
    }

    typeError("internal error: unknown statement node");
}

// ---------------------------------------------------------------------------
// Programs:  |- program(x1,...,xm) { S; return e } ok
// ---------------------------------------------------------------------------
// T-PROGRAM: parameters are distinct Int names in the outermost frame. The
// body is checked in that same frame (it is not a block), so the final
// expression can use top-level lets but not names local to nested blocks.
// The result must be an Int. Throws on the first type error found.
inline void checkProgram(const Program& program) {
    TypeEnv gamma;
    for (const auto& name : program.inputs) {
        if (gamma.inCurrentFrame(name)) typeError("duplicate parameter: " + name);
        gamma.declare(name, Type::Int);
    }
    checkSequence(program.body, gamma);
    require(infer(*program.result, gamma), Type::Int, "the program result", *program.result);
}
