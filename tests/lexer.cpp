#include "../src/lexer.hpp"
#include <cassert>
#include <iostream>
int main() {
    using K=TokenKind;
    auto ts=lex("let whileCount = new(42); // ignored\r\nwhileCount := !whileCount + 1;\n");
    std::vector<K> expected={K::Let,K::Identifier,K::Equal,K::New,K::LParen,K::Integer,K::RParen,K::Semicolon,K::Identifier,K::Assign,K::Deref,K::Identifier,K::Plus,K::Integer,K::Semicolon,K::End};
    assert(ts.size()==expected.size());
    for(std::size_t i=0;i<ts.size();++i) assert(ts[i].kind==expected[i]);
    assert(ts[1].text=="whileCount" && ts[8].line==2 && ts[8].column==1);
    auto ops=lex("<= == = - * ! :=");
    std::vector<K> kinds={K::Le,K::Eq,K::Equal,K::Minus,K::Star,K::Deref,K::Assign,K::End};
    assert(ops.size()==kinds.size()); for(std::size_t i=0;i<ops.size();++i) assert(ops[i].kind==kinds[i]);
    assert(lex("// comment").size()==1);
    assert(lex("").size()==1);
    assert(lex("true false skip if else program return while let new").size()==11);
    for(auto bad:{"@",":","<","/"}) { bool failed=false; try { lex(bad); } catch(const std::runtime_error&) { failed=true; } assert(failed); }
    std::cout<<"Lexer checks passed.\n";
}
