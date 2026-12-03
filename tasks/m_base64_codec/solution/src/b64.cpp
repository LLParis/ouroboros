#include "b64.hpp"

static const char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

// Value of an alphabet character, or -1 for anything else.
static int value_of(char c) {
    static const struct Table {
        signed char v[128];
        Table() {
            for (signed char& x : v) x = -1;
            for (int i = 0; i < 64; ++i) v[static_cast<int>(kAlphabet[i])] = static_cast<signed char>(i);
        }
    } table;
    unsigned char u = static_cast<unsigned char>(c);
    return u < 128 ? table.v[u] : -1;
}

std::size_t b64_encoded_length(std::size_t n) { return (n + 2) / 3 * 4; }

std::string b64_encode(const unsigned char* data, std::size_t n) {
    std::string out;
    out.reserve(b64_encoded_length(n));
    std::size_t i = 0;
    for (; i + 3 <= n; i += 3) {
        unsigned group = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
        out += kAlphabet[group >> 18];
        out += kAlphabet[(group >> 12) & 63];
        out += kAlphabet[(group >> 6) & 63];
        out += kAlphabet[group & 63];
    }
    std::size_t rest = n - i;
    if (rest == 1) {
        unsigned group = data[i] << 16;
        out += kAlphabet[group >> 18];
        out += kAlphabet[(group >> 12) & 63];
        out += "==";
    } else if (rest == 2) {
        unsigned group = (data[i] << 16) | (data[i + 1] << 8);
        out += kAlphabet[group >> 18];
        out += kAlphabet[(group >> 12) & 63];
        out += kAlphabet[(group >> 6) & 63];
        out += '=';
    }
    return out;
}

std::optional<std::size_t> b64_decoded_length(std::string_view text) {
    if (text.size() % 4 != 0) return std::nullopt;
    if (text.empty()) return std::size_t(0);
    std::size_t pad = 0;
    if (text.back() == '=') pad = text[text.size() - 2] == '=' ? 2 : 1;
    std::size_t symbols = text.size() - pad;
    for (std::size_t i = 0; i < symbols; ++i) {
        if (value_of(text[i]) < 0) return std::nullopt;
    }
    int last = value_of(text[symbols - 1]);
    if (pad == 2 && (last & 15) != 0) return std::nullopt;
    if (pad == 1 && (last & 3) != 0) return std::nullopt;
    return text.size() / 4 * 3 - pad;
}

std::optional<std::size_t> b64_decode_into(std::string_view text, unsigned char* out, std::size_t cap) {
    std::optional<std::size_t> need = b64_decoded_length(text);
    if (!need || *need > cap) return std::nullopt;
    std::size_t done = 0;
    for (std::size_t i = 0; i < text.size(); i += 4) {
        unsigned group = 0;
        for (std::size_t j = 0; j < 4; ++j) {
            char c = text[i + j];
            group = (group << 6) | (c == '=' ? 0u : static_cast<unsigned>(value_of(c)));
        }
        for (int shift = 16; shift >= 0 && done < *need; shift -= 8) {
            out[done++] = static_cast<unsigned char>(group >> shift);
        }
    }
    return need;
}

std::optional<Bytes> b64_decode(std::string_view text) {
    std::optional<std::size_t> need = b64_decoded_length(text);
    if (!need) return std::nullopt;
    Bytes out(*need);
    b64_decode_into(text, out.data(), out.size());
    return out;
}

