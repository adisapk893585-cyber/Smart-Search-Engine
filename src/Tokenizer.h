#pragma once
#include <string>
#include <string_view>
#include <vector>

// Splits text into lowercase words of ASCII letters and digits.
// Documents and queries must use the same rules or they would never match.
std::vector<std::string> tokenize(std::string_view text);
