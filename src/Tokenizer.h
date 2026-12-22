#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

struct Token {
    std::string word;        // lowercase
    std::size_t begin, end;  // where it was in the text: [begin, end)
};

// Splits UTF-8 text into words of letters and digits. Characters outside ASCII
// count as letters, so "café" stays whole, except common punctuation such as
// curly quotes and dashes. Only A-Z are lowercased.
// Documents and queries must use the same rules or they would never match.
std::vector<Token> tokenizeWithPositions(std::string_view text);

// Just the words.
std::vector<std::string> tokenize(std::string_view text);
