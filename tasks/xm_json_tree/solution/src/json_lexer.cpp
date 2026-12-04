#include "json_lexer.hpp"

#include <cmath>
#include <cstdlib>

static bool is_digit(char c) { return c >= '0' && c <= '9'; }
static bool is_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool is_word(char c) { return is_alpha(c) || is_digit(c) || c == '_'; }

static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void append_utf8(std::string& out, unsigned cp) {
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

// Reads four hex digits at in[p..p+3]; -1 when they are not all there.
static int hex4(std::string_view in, std::size_t p) {
    if (p + 4 > in.size()) return -1;
    int v = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        int h = hex_value(in[p + i]);
        if (h < 0) return -1;
        v = v * 16 + h;
    }
    return v;
}

Token Lexer::next() {
    while (pos_ < in_.size() && (in_[pos_] == ' ' || in_[pos_] == '\t' || in_[pos_] == '\n' || in_[pos_] == '\r')) ++pos_;
    Token tok;
    tok.offset = pos_;
    if (pos_ >= in_.size()) return tok;
    std::size_t start = pos_;
    char c = in_[pos_];
    switch (c) {
        case '{': tok.kind = Token::Kind::LBrace; ++pos_; return tok;
        case '}': tok.kind = Token::Kind::RBrace; ++pos_; return tok;
        case '[': tok.kind = Token::Kind::LBracket; ++pos_; return tok;
        case ']': tok.kind = Token::Kind::RBracket; ++pos_; return tok;
        case ',': tok.kind = Token::Kind::Comma; ++pos_; return tok;
        case ':': tok.kind = Token::Kind::Colon; ++pos_; return tok;
        case '"': return lex_string(start);
        default: break;
    }
    if (c == '-' || is_digit(c)) return lex_number(start);
    if (is_alpha(c)) {
        std::size_t p = pos_;
        while (p < in_.size() && is_word(in_[p])) ++p;
        std::string_view word = in_.substr(start, p - start);
        if (word == "true") tok.kind = Token::Kind::True;
        else if (word == "false") tok.kind = Token::Kind::False;
        else if (word == "null") tok.kind = Token::Kind::Null;
        else throw ParseError(start, "unknown word");
        pos_ = p;
        return tok;
    }
    throw ParseError(start, "unexpected character");
}

Token Lexer::lex_number(std::size_t start) {
    std::size_t n = in_.size();
    std::size_t p = start;
    if (in_[p] == '-') ++p;
    if (p >= n || !is_digit(in_[p])) throw ParseError(start, "bad number");
    if (in_[p] == '0') {
        ++p;
    } else {
        while (p < n && is_digit(in_[p])) ++p;
    }
    if (p < n && in_[p] == '.') {
        ++p;
        if (p >= n || !is_digit(in_[p])) throw ParseError(start, "bad number");
        while (p < n && is_digit(in_[p])) ++p;
    }
    if (p < n && (in_[p] == 'e' || in_[p] == 'E')) {
        ++p;
        if (p < n && (in_[p] == '+' || in_[p] == '-')) ++p;
        if (p >= n || !is_digit(in_[p])) throw ParseError(start, "bad number");
        while (p < n && is_digit(in_[p])) ++p;
    }
    if (p < n && (is_word(in_[p]) || in_[p] == '.')) throw ParseError(start, "bad number");
    std::string text(in_.substr(start, p - start));
    double value = std::strtod(text.c_str(), nullptr);
    if (!std::isfinite(value)) throw ParseError(start, "number out of range");
    Token tok;
    tok.kind = Token::Kind::Number;
    tok.offset = start;
    tok.number = value;
    pos_ = p;
    return tok;
}

Token Lexer::lex_string(std::size_t start) {
    std::size_t n = in_.size();
    std::size_t p = start + 1;
    scratch_.clear();
    for (;;) {
        if (p >= n) throw ParseError(start, "unterminated string");
        char c = in_[p];
        if (c == '"') break;
        if (static_cast<unsigned char>(c) < 0x20) throw ParseError(start, "control character in string");
        if (c != '\\') {
            scratch_.push_back(c);
            ++p;
            continue;
        }
        ++p;
        if (p >= n) throw ParseError(start, "unterminated string");
        switch (in_[p]) {
            case '"': scratch_.push_back('"'); break;
            case '\\': scratch_.push_back('\\'); break;
            case '/': scratch_.push_back('/'); break;
            case 'b': scratch_.push_back('\b'); break;
            case 'f': scratch_.push_back('\f'); break;
            case 'n': scratch_.push_back('\n'); break;
            case 'r': scratch_.push_back('\r'); break;
            case 't': scratch_.push_back('\t'); break;
            case 'u': {
                int cp = hex4(in_, p + 1);
                if (cp < 0) throw ParseError(start, "bad \\u escape");
                p += 4;
                if (cp >= 0xDC00 && cp <= 0xDFFF) throw ParseError(start, "lone low surrogate");
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    int low = -1;
                    if (p + 2 < n && in_[p + 1] == '\\' && in_[p + 2] == 'u') low = hex4(in_, p + 3);
                    if (low < 0xDC00 || low > 0xDFFF) throw ParseError(start, "lone high surrogate");
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    p += 6;
                }
                append_utf8(scratch_, static_cast<unsigned>(cp));
                break;
            }
            default: throw ParseError(start, "bad escape");
        }
        ++p;
    }
    Token tok;
    tok.kind = Token::Kind::String;
    tok.offset = start;
    tok.text = scratch_;
    pos_ = p + 1;
    return tok;
}

