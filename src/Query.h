#pragma once
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A parsed query, as a tree.
//
//   query  := both (OR both)*
//   both   := group ((AND | NOT) group)*
//   group  := item item*                  words side by side mean "any of these"
//   item   := word | "a phrase" | ( query )
//
// So NOT binds like "and not", and both bind tighter than OR.
// AND, OR and NOT must be in capitals. Every word or phrase that is not under
// NOT adds to the score of the documents containing it.
struct Query {
    enum class Kind { Phrase, And, Or, Not };  // Not: left but not right

    Kind kind;
    std::vector<std::string> words;  // Phrase only; a single word is a phrase of one
    std::unique_ptr<Query> left, right;
};

// Throws std::runtime_error with a readable message if the query is invalid.
std::unique_ptr<Query> parseQuery(std::string_view text);
