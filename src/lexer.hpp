#pragma once
#include <string>
#include <vector>
#include <stdexcept>
#include <unordered_map>
#include <cstddef>

// The token kind and its original lexeme are separate; positions are 1-based.
#define REFIMP_TOKENS(X) X(Program) X(Let) X(Return) X(If) X(Else) X(While) X(Skip) X(New) X(True) X(False) X(Identifier) X(Integer) X(Plus) X(Minus) X(Star) X(Le) X(Eq) X(Deref) X(Assign) X(Equal) X(LParen) X(RParen) X(LBrace) X(RBrace) X(Semicolon) X(Comma) X(End)
enum class TokenKind {
#define X(name) name,
    REFIMP_TOKENS(X)
#undef X
};
inline const char* token_name(TokenKind kind) {
    switch (kind) {
#define X(name) case TokenKind::name: return #name;
        REFIMP_TOKENS(X)
#undef X
    }
    return "Unknown";
}
#undef REFIMP_TOKENS
struct Token { TokenKind kind; std::string text; std::size_t line, column; };
inline bool digit(char c) { return c >= '0' && c <= '9'; }
inline bool ident_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
inline std::vector<Token> lex(const std::string& source) {
    using K = TokenKind;
    const std::unordered_map<std::string,K> keywords = {
        {"program",K::Program},{"let",K::Let},{"return",K::Return},{"if",K::If},
        {"else",K::Else},{"while",K::While},{"skip",K::Skip},{"new",K::New},
        {"true",K::True},{"false",K::False}
    };
    std::vector<Token> result;
    std::size_t i=0, line=1, column=1;
    
    auto advance = [&]() { char c=source[i++]; if (c=='\r') { ++line; column=1; }
        else if (c=='\n') { if (i<2 || source[i-2]!='\r') ++line; column=1; }
        else ++column; };
    
    while (i<source.size()) {
        char c=source[i];
        if (c==' ' || c=='\t' || c=='\r' || c=='\n') { advance(); continue; }
        if (c=='/' && i+1<source.size() && source[i+1]=='/') {
            while (i<source.size() && source[i]!='\r' && source[i]!='\n') advance();
            continue;
        }
        const auto start=i, l=line, col=column;
        auto emit=[&](K kind) { result.push_back({kind,source.substr(start,i-start),l,col}); };
        if (ident_start(c)) {
            do { advance(); } while(i<source.size() && (ident_start(source[i]) || digit(source[i])));
            auto it=keywords.find(source.substr(start,i-start));
            emit(it==keywords.end()?K::Identifier:it->second); continue;
        }
        if (digit(c)) {
            do { advance(); } while(i<source.size() && digit(source[i]));
            emit(K::Integer); continue;
        }
        advance();
        if (i<source.size() && source[i]=='=') {
            if (c==':' || c=='<' || c=='=') { advance(); emit(c==':'?K::Assign:c=='<'?K::Le:K::Eq); continue; }
        }
        switch(c) {
            case '+': emit(K::Plus); break; case '-': emit(K::Minus); break;
            case '*': emit(K::Star); break; case '!': emit(K::Deref); break;
            case '=': emit(K::Equal); break; case '(': emit(K::LParen); break;
            case ')': emit(K::RParen); break; case '{': emit(K::LBrace); break;
            case '}': emit(K::RBrace); break; case ';': emit(K::Semicolon); break;
            case ',': emit(K::Comma); break;
            default: throw std::runtime_error("lexical error at "+std::to_string(l)+":"+std::to_string(col)+": unexpected character '"+c+"'");
        }
    }
    result.push_back({K::End,"",line,column});
    return result;
}
