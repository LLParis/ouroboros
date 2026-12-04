#include "parse.hpp"

#include <cctype>
#include <cstdlib>
#include <utility>

namespace {

class Parser {
public:
    explicit Parser(const std::string& text) : text_(text) {}

    Ptr formula() {
        Ptr tree = sum();
        skip();
        if (pos_ != text_.size()) throw ParseError(pos_, "unexpected character");
        return tree;
    }

private:
    void skip() {
        while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\t')) ++pos_;
    }

    bool eat(char c) {
        skip();
        if (pos_ < text_.size() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    Ptr sum() {
        Ptr left = product();
        while (true) {
            if (eat('+')) {
                left = std::make_unique<Binary>('+', std::move(left), product());
            } else if (eat('-')) {
                left = std::make_unique<Binary>('-', std::move(left), product());
            } else {
                return left;
            }
        }
    }

    Ptr product() {
        Ptr left = factor();
        while (true) {
            if (eat('*')) {
                left = std::make_unique<Binary>('*', std::move(left), factor());
            } else if (eat('/')) {
                left = std::make_unique<Binary>('/', std::move(left), factor());
            } else {
                return left;
            }
        }
    }

    Ptr factor() {
        if (eat('-')) return std::make_unique<Unary>(factor());
        return power();
    }

    Ptr base() {
        return operand();
    }

    Ptr exponent() {
        if (eat('-')) return std::make_unique<Unary>(exponent());
        return power();
    }

    Ptr power() {
        Ptr left = base();
        if (eat('^')) left = std::make_unique<Binary>('^', std::move(left), exponent());
        return left;
    }

    Ptr operand() {
        skip();
        if (pos_ >= text_.size()) throw ParseError(pos_, "the formula ends too early");
        const char c = text_[pos_];
        if (c == '(') {
            ++pos_;
            Ptr inner = sum();
            if (!eat(')')) throw ParseError(pos_, "missing ')'");
            return inner;
        }
        if (std::isdigit(static_cast<unsigned char>(c))) {
            const std::size_t start = pos_;
            while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) ++pos_;
            if (pos_ + 1 < text_.size() && text_[pos_] == '.' &&
                std::isdigit(static_cast<unsigned char>(text_[pos_ + 1]))) {
                ++pos_;
                while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) ++pos_;
            }
            return std::make_unique<Num>(std::strtod(text_.substr(start, pos_ - start).c_str(), nullptr));
        }
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            const std::size_t start = pos_;
            while (pos_ < text_.size() &&
                   (std::isalnum(static_cast<unsigned char>(text_[pos_])) || text_[pos_] == '_')) {
                ++pos_;
            }
            return std::make_unique<Var>(text_.substr(start, pos_ - start));
        }
        throw ParseError(pos_, "an operand was expected");
    }

    const std::string& text_;
    std::size_t pos_ = 0;
};

}  // namespace

Ptr parse(const std::string& text) { return Parser(text).formula(); }
