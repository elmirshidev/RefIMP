#pragma once
#include <cstdint>
#include <memory>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

struct Ref { std::size_t address; };
using Value = std::variant<std::int64_t, bool, Ref>;

inline std::int64_t integer(const Value& v) {
    if (auto p = std::get_if<std::int64_t>(&v)) return *p;
    throw std::runtime_error("expected an Int value");
}
inline bool boolean(const Value& v) {
    if (auto p = std::get_if<bool>(&v)) return *p;
    throw std::runtime_error("expected a Bool value");
}
inline Ref reference(const Value& v) {
    if (auto p = std::get_if<Ref>(&v)) return *p;
    throw std::runtime_error("expected a Ref Int value");
}

struct State {
    // Innermost frame is scopes.back(). Bindings are immutable; declarations
    // may only shadow bindings in outer frames, never within one frame.
    std::vector<std::unordered_map<std::string, Value>> scopes{1};
    std::unordered_map<std::size_t, std::int64_t> heap;
    std::size_t next_address = 0;

    Value lookup(const std::string& name) const {
        for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
            auto found = it->find(name);
            if (found != it->end()) return found->second;
        }
        throw std::runtime_error("unbound variable: " + name);
    }
    void declare(const std::string& name, Value value) {
        auto& frame = scopes.back();
        if (frame.count(name)) throw std::runtime_error("duplicate declaration: " + name);
        frame.emplace(name, std::move(value));
    }
    Ref allocate(std::int64_t n) {
        if (next_address == std::numeric_limits<std::size_t>::max()) throw std::runtime_error("heap exhausted");
        auto address = next_address++;
        heap[address] = n;
        return Ref{address};
    }
    std::int64_t load(Ref r) const {
        auto it = heap.find(r.address);
        if (it == heap.end()) throw std::runtime_error("invalid heap address");
        return it->second;
    }
    void store(Ref r, std::int64_t n) {
        auto it = heap.find(r.address);
        if (it == heap.end()) throw std::runtime_error("invalid heap address");
        it->second = n;
    }
};

struct Expr {
    virtual ~Expr() = default;
    virtual Value eval(State& state) const = 0;
};
using E = std::shared_ptr<const Expr>;

struct IntLit : Expr {
    std::int64_t value;
    explicit IntLit(std::int64_t n) : value(n) {}
    Value eval(State&) const override { return value; }
};
struct BoolLit : Expr {
    bool value;
    explicit BoolLit(bool b) : value(b) {}
    Value eval(State&) const override { return value; }
};
struct Variable : Expr {
    std::string name;
    explicit Variable(std::string n) : name(std::move(n)) {}
    Value eval(State& s) const override { return s.lookup(name); }
};
enum class Op { Add, Sub, Mul, Le, Eq };
inline std::int64_t checked(Op op, std::int64_t a, std::int64_t b) {
    using L = std::numeric_limits<std::int64_t>;
    const auto lo = L::min(), hi = L::max();
    if (op == Op::Add) {
        if ((b > 0 && a > hi-b) || (b < 0 && a < lo-b)) throw std::runtime_error("integer overflow");
        return a+b;
    }
    if (op == Op::Sub) {
        if ((b > 0 && a < lo+b) || (b < 0 && a > hi+b)) throw std::runtime_error("integer overflow");
        return a-b;
    }
    if ((a > 0 && b > 0 && a > hi/b) || (a > 0 && b < 0 && b < lo/a) ||
        (a < 0 && b > 0 && a < lo/b) || (a < 0 && b < 0 && a < hi/b))
        throw std::runtime_error("integer overflow");
    return a*b;
}
struct Binary : Expr {
    Op op; E left, right;
    Binary(Op op, E l, E r) : op(op), left(std::move(l)), right(std::move(r)) {}
    Value eval(State& s) const override {
        // Left-to-right evaluation: both expressions can change the heap.
        std::int64_t a = integer(left->eval(s));
        std::int64_t b = integer(right->eval(s));
        switch (op) {
            case Op::Add: return checked(op,a,b);
            case Op::Sub: return checked(op,a,b);
            case Op::Mul: return checked(op,a,b);
            case Op::Le:  return a <= b;
            case Op::Eq:  return a == b;
        }
        throw std::runtime_error("unknown binary operator");
    }
};
struct New : Expr {
    E initial;
    explicit New(E e) : initial(std::move(e)) {}
    Value eval(State& s) const override { return s.allocate(integer(initial->eval(s))); }
};
struct Deref : Expr {
    E pointer;
    explicit Deref(E e) : pointer(std::move(e)) {}
    Value eval(State& s) const override { return s.load(reference(pointer->eval(s))); }
};

struct Stmt {
    virtual ~Stmt() = default;
    virtual void exec(State& state) const = 0;
};
using S = std::shared_ptr<const Stmt>;
struct Let : Stmt {
    std::string name; E rhs;
    Let(std::string n, E e) : name(std::move(n)), rhs(std::move(e)) {}
    void exec(State& state) const override { state.declare(name, rhs->eval(state)); }
};
struct Skip : Stmt {
    void exec(State&) const override {}
};
struct Write : Stmt {
    E pointer, rhs;
    Write(E p, E e) : pointer(std::move(p)), rhs(std::move(e)) {}
    void exec(State& state) const override {
        Ref r = reference(pointer->eval(state));
        std::int64_t n = integer(rhs->eval(state));
        state.store(r, n);
    }
};
struct Block : Stmt {
    std::vector<S> statements;
    explicit Block(std::vector<S> xs) : statements(std::move(xs)) {}
    void exec(State& state) const override {
        state.scopes.emplace_back();
        try { for (const auto& stmt : statements) stmt->exec(state); }
        catch (...) { state.scopes.pop_back(); throw; }
        state.scopes.pop_back();
    }
};
struct If : Stmt {
    E cond; S yes, no;
    If(E c, S y, S n) : cond(std::move(c)), yes(std::move(y)), no(std::move(n)) {}
    void exec(State& s) const override { (boolean(cond->eval(s)) ? yes : no)->exec(s); }
};
struct While : Stmt {
    E cond; S body;
    While(E c, S b) : cond(std::move(c)), body(std::move(b)) {}
    void exec(State& s) const override { while (boolean(cond->eval(s))) body->exec(s); }
};

template <typename T, typename... Args>
std::shared_ptr<const T> node(Args&&... args) {
    return std::make_shared<const T>(std::forward<Args>(args)...);
}
inline E I(std::int64_t n) { return node<IntLit>(n); }
inline E V(const std::string& n) { return node<Variable>(n); }
inline E bin(Op o, E a, E b) { return node<Binary>(o, std::move(a), std::move(b)); }
inline E plus(E a, E b) { return bin(Op::Add, a, b); }
inline E minus(E a, E b) { return bin(Op::Sub, a, b); }
inline E times(E a, E b) { return bin(Op::Mul, a, b); }
inline E le(E a, E b) { return bin(Op::Le, a, b); }

struct Program { std::vector<std::string> inputs; std::vector<S> body; E result; };

