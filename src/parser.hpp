#pragma once
#include "ast.hpp"
#include "lexer.hpp"

// A recursive-descent parser: each function implements one grammar rule.
// It builds AST nodes, but never evaluates them or changes runtime state.
class Parser {
    using K = TokenKind;
    std::vector<Token> tokens;
    std::size_t pos = 0;

    const Token& peek() const { return tokens.at(pos); }
    bool at(K kind) const { return peek().kind == kind; }

    // Consume a token only if it matches the requested kind.
    bool match(K kind) {
        if (!at(kind)) return false;
        ++pos;
        return true;
    }

    [[noreturn]] void error(const Token& t, const std::string& message) const {
        throw std::runtime_error("syntax error at " + std::to_string(t.line) + ":" +
                                 std::to_string(t.column) + ": " + message);
    }

    // Unlike match(), expect() reports an error if the token is absent.
    Token expect(K kind) {
        const Token t = peek();
        if (!match(kind))
            error(t, std::string("expected ") + token_name(kind) +
                     ", found " + token_name(t.kind));
        return t;
    }

    // Convert a decimal token, rejecting values outside the signed Int range.
    E parseInteger() {
        Token t = expect(K::Integer);
        try {
            return I(std::stoll(t.text));
        } catch (const std::out_of_range&) {
            error(t, "integer literal out of range");
        }
    }

    // Primary ::= INTEGER | true | false | ID | new(Expr) | (Expr)
    E parsePrimary() {
        if (at(K::Integer)) return parseInteger();
        if (match(K::True)) return node<BoolLit>(true);
        if (match(K::False)) return node<BoolLit>(false);
        if (at(K::Identifier)) return V(expect(K::Identifier).text);
        if (match(K::New)) {
            expect(K::LParen);
            E initial = parseExpression();
            expect(K::RParen);
            return node<New>(initial);
        }
        if (match(K::LParen)) {
            E e = parseExpression();
            expect(K::RParen);
            return e;
        }
        error(peek(), "expected an expression");
    }

    // Unary operators bind more tightly than multiplication.
    E parseUnary() {
        if (match(K::Deref)) return node<Deref>(parseUnary());
        if (match(K::Minus)) {
            // Allow INT64_MIN as a special signed literal. Its positive
            // magnitude cannot be represented by an ordinary IntLit.
            if (at(K::Integer)) {
                const auto& text = peek().text;
                auto first = text.find_first_not_of('0');
                if (first != std::string::npos && text.substr(first) == "9223372036854775808") {
                    expect(K::Integer);
                    return I(std::numeric_limits<std::int64_t>::min());
                }
            }
            return minus(I(0), parseUnary());
        }
        return parsePrimary();
    }

    // The loops fold operators to the left: a-b-c becomes (a-b)-c.
    E parseProduct() {
        E left = parseUnary();
        while (match(K::Star)) left = times(left, parseUnary());
        return left;
    }

    E parseAdditive() {
        E left = parseProduct();
        while (at(K::Plus) || at(K::Minus)) {
            K op = peek().kind;
            ++pos;
            left = bin(op == K::Plus ? Op::Add : Op::Sub, left, parseProduct());
        }
        return left;
    }

    // Comparisons are non-associative: a <= b <= c is not valid syntax.
    E parseComparison() {
        E left = parseAdditive();
        if (at(K::Le) || at(K::Eq)) {
            K op = peek().kind;
            ++pos;
            left = bin(op == K::Le ? Op::Le : Op::Eq, left, parseAdditive());
            if (at(K::Le) || at(K::Eq)) error(peek(), "chained comparisons are not allowed");
        }
        return left;
    }

    E parseExpression() { return parseComparison(); }

    // Block ::= '{' { Statement } '}'
    S parseBlock() {
        expect(K::LBrace);
        std::vector<S> statements;
        while (!at(K::RBrace)) {
            if (at(K::End)) error(peek(), "expected closing brace");
            statements.push_back(parseStatement());
        }
        expect(K::RBrace);
        return node<Block>(std::move(statements));
    }

    S parseStatement() {
        if (match(K::Let)) {
            std::string name = expect(K::Identifier).text;
            expect(K::Equal);
            E rhs = parseExpression();
            expect(K::Semicolon);
            return node<Let>(name, rhs);
        }
        if (match(K::Skip)) {
            expect(K::Semicolon);
            return node<Skip>();
        }
        if (match(K::If)) {
            expect(K::LParen);
            E condition = parseExpression();
            expect(K::RParen);
            S yes = parseBlock();
            expect(K::Else);
            S no = parseBlock();
            return node<If>(condition, yes, no);
        }
        if (match(K::While)) {
            expect(K::LParen);
            E condition = parseExpression();
            expect(K::RParen);
            S body = parseBlock();
            return node<While>(condition, body);
        }
        if (at(K::LBrace)) return parseBlock();

        // The top-level loop in parseProgram stops at `return`, so reaching
        // one here means it is nested inside a block, branch or loop.
        if (at(K::Return)) error(peek(), "return is only allowed once, at the end of the program");

        // The only assignment form writes to a reference. Whether the
        // operands have the required types is checked later, not here.
        E target = parseExpression();
        // Help users who expect direct variable assignment, which RefIMP removed.
        if (at(K::Equal)) error(peek(), "'=' is only used in let; write to a reference with ':='");
        expect(K::Assign);
        E rhs = parseExpression();
        expect(K::Semicolon);
        return node<Write>(target, rhs);
    }

public:
    explicit Parser(std::vector<Token> ts) : tokens(std::move(ts)) {}

    Program parseProgram() {
        Program program;
        expect(K::Program);
        expect(K::LParen);
        if (!at(K::RParen)) {
            do {
                program.inputs.push_back(expect(K::Identifier).text);
            } while (match(K::Comma));
        }
        expect(K::RParen);
        expect(K::LBrace);

        // Do not create a Block here: parameters and top-level declarations
        // share one scope, which must remain alive for the final expression.
        while (!at(K::Return)) {
            if (at(K::End) || at(K::RBrace)) error(peek(), "expected final return expression");
            program.body.push_back(parseStatement());
        }
        expect(K::Return);
        program.result = parseExpression();
        expect(K::Semicolon);
        expect(K::RBrace);
        expect(K::End); // Reject trailing source text.
        return program;
    }
};
