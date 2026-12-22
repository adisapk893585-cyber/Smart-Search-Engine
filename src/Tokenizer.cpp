#include "Tokenizer.h"

#include <utility>

namespace {

// If a punctuation character outside ASCII starts here, its length in bytes.
std::size_t punctuationLength(std::string_view text, std::size_t i) {
    auto byte = [&](std::size_t k) { return k < text.size() ? static_cast<unsigned char>(text[k]) : 0; };
    if (byte(i) == 0xC2) return 2;                                              // U+0080-00BF: no-break space, « »
    if (byte(i) == 0xE2 && (byte(i + 1) == 0x80 || byte(i + 1) == 0x81)) return 3;  // U+2000-207F: dashes, quotes
    if (byte(i) == 0xE3 && byte(i + 1) == 0x80) return 3;                       // U+3000-303F: East Asian
    return 0;
}

}  // namespace

std::vector<Token> tokenizeWithPositions(std::string_view text) {
    std::vector<Token> tokens;
    std::string word;
    std::size_t begin = 0;
    auto finish = [&](std::size_t end) {
        if (!word.empty()) tokens.push_back({std::move(word), begin, end});
        word.clear();
    };
    for (std::size_t i = 0; i < text.size();) {
        if (const std::size_t skip = punctuationLength(text, i)) {
            finish(i);
            i += skip;
            continue;
        }
        char ch = text[i];
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        const bool letter = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || static_cast<unsigned char>(ch) >= 0x80;
        if (letter) {
            if (word.empty()) begin = i;
            word += ch;
        } else {
            finish(i);
        }
        ++i;
    }
    finish(text.size());
    return tokens;
}

std::vector<std::string> tokenize(std::string_view text) {
    std::vector<std::string> words;
    for (auto& token : tokenizeWithPositions(text)) words.push_back(std::move(token.word));
    return words;
}
