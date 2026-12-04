#include "json_parser.hpp"

#include <string>

#include "json_lexer.hpp"

namespace {

Value parse_value(Lexer& lx, const Token& tok, std::size_t depth, std::size_t max_depth);

Value parse_array(Lexer& lx, const Token& open, std::size_t depth, std::size_t max_depth) {
    if (depth >= max_depth) throw ParseError(open.offset, "nesting too deep");
    Value out;
    out.kind = Value::Kind::Array;
    Token t = lx.next();
    if (t.kind == Token::Kind::RBracket) return out;
    for (;;) {
        out.items.push_back(parse_value(lx, t, depth + 1, max_depth));
        t = lx.next();
        if (t.kind == Token::Kind::RBracket) break;
        if (t.kind != Token::Kind::Comma) throw ParseError(t.offset, "expected ',' or ']'");
        t = lx.next();
    }
    return out;
}

Value parse_object(Lexer& lx, const Token& open, std::size_t depth, std::size_t max_depth) {
    if (depth >= max_depth) throw ParseError(open.offset, "nesting too deep");
    Value out;
    out.kind = Value::Kind::Object;
    Token t = lx.next();
    if (t.kind == Token::Kind::RBrace) return out;
    for (;;) {
        if (t.kind != Token::Kind::String) throw ParseError(t.offset, "expected a string key");
        std::string key(t.text);
        Token colon = lx.next();
        if (colon.kind != Token::Kind::Colon) throw ParseError(colon.offset, "expected ':'");
        Value value = parse_value(lx, lx.next(), depth + 1, max_depth);
        bool replaced = false;
        for (auto& m : out.members) {
            if (m.first == key) {
                m.second = std::move(value);
                replaced = true;
                break;
            }
        }
        if (!replaced) out.members.emplace_back(std::string(key), std::move(value));
        t = lx.next();
        if (t.kind == Token::Kind::RBrace) break;
        if (t.kind != Token::Kind::Comma) throw ParseError(t.offset, "expected ',' or '}'");
        t = lx.next();
    }
    return out;
}

Value parse_value(Lexer& lx, const Token& tok, std::size_t depth, std::size_t max_depth) {
    Value out;
    switch (tok.kind) {
        case Token::Kind::Null: return out;
        case Token::Kind::True:
            out.kind = Value::Kind::Bool;
            out.boolean = true;
            return out;
        case Token::Kind::False:
            out.kind = Value::Kind::Bool;
            return out;
        case Token::Kind::Number:
            out.kind = Value::Kind::Number;
            out.number = tok.number;
            return out;
        case Token::Kind::String:
            out.kind = Value::Kind::String;
            out.string = std::string(tok.text);
            return out;
        case Token::Kind::LBracket: return parse_array(lx, tok, depth, max_depth);
        case Token::Kind::LBrace: return parse_object(lx, tok, depth, max_depth);
        default: throw ParseError(tok.offset, "unexpected token");
    }
}

}  // namespace

Value parse_json(std::string_view text, std::size_t max_depth) {
    Lexer lx(text);
    Token first = lx.next();
    Value out = parse_value(lx, first, 0, max_depth);
    Token rest = lx.next();
    if (rest.kind != Token::Kind::End) throw ParseError(rest.offset, "unexpected text after the document");
    return out;
}

