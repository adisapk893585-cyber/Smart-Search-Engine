#include "Query.h"

#include <stdexcept>
#include <utility>

#include "Tokenizer.h"

namespace {

using Node = std::unique_ptr<Query>;
constexpr int kMaxDepth = 100;  // stops deep nesting from exhausting the stack

Node combine(Query::Kind kind, Node left, Node right) {
    return std::make_unique<Query>(Query{kind, {}, std::move(left), std::move(right)});
}

class QueryParser {
public:
    explicit QueryParser(std::string_view text) : text_(text) { advance(); }

    Node parse() {
        Node query = parseOr();
        if (token_ == ")") throw std::runtime_error("Unexpected )");
        return query;
    }

private:
    std::string_view text_;
    std::string_view token_;  // empty at the end
    std::size_t next_ = 0;

    static bool isSpace(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

    void advance() {
        while (next_ < text_.size() && isSpace(text_[next_])) ++next_;
        const std::size_t start = next_;
        if (start == text_.size()) {
            token_ = {};
        } else if (text_[start] == '"') {
            const std::size_t end = text_.find('"', start + 1);
            if (end == std::string_view::npos) throw std::runtime_error("Missing closing quote");
            next_ = end + 1;
            token_ = text_.substr(start, next_ - start);
        } else if (text_[start] == '(' || text_[start] == ')') {
            token_ = text_.substr(next_++, 1);
        } else {
            while (next_ < text_.size() && !isSpace(text_[next_]) &&
                   std::string_view("()\"").find(text_[next_]) == std::string_view::npos)
                ++next_;
            token_ = text_.substr(start, next_ - start);
        }
    }

    bool accept(std::string_view expected) {
        if (token_ != expected) return false;
        advance();
        return true;
    }

    Node parseOr() {
        Node left = parseAnd();
        while (accept("OR")) left = combine(Query::Kind::Or, std::move(left), parseAnd());
        return left;
    }

    Node parseAnd() {
        Node left = parseGroup();
        for (;;) {
            if (accept("AND")) left = combine(Query::Kind::And, std::move(left), parseGroup());
            else if (accept("NOT")) left = combine(Query::Kind::Not, std::move(left), parseGroup());
            else return left;
        }
    }

    bool atItem() const {
        return !token_.empty() && token_ != ")" && token_ != "AND" && token_ != "OR" && token_ != "NOT";
    }

    Node parseGroup() {
        if (!atItem())
            throw std::runtime_error(token_.empty() ? "Expected a word at the end of the query"
                                                    : "Expected a word before " + std::string(token_));
        Node group;
        while (atItem()) {
            Node item = parseItem();
            if (!item) continue;  // only punctuation
            group = group ? combine(Query::Kind::Or, std::move(group), std::move(item)) : std::move(item);
        }
        if (!group) throw std::runtime_error("Expected a word containing letters or digits");
        return group;
    }

    Node parseItem() {
        if (accept("(")) {
            if (++depth_ > kMaxDepth) throw std::runtime_error("Too many nested brackets");
            Node inside = parseOr();
            --depth_;
            if (!accept(")")) throw std::runtime_error("Missing )");
            return inside;
        }
        // Words such as "state-of-the-art" split into several and stay a phrase
        auto words = tokenize(token_);
        advance();
        if (words.empty()) return nullptr;
        return std::make_unique<Query>(Query{Query::Kind::Phrase, std::move(words), nullptr, nullptr});
    }

    int depth_ = 0;
};

}  // namespace

std::unique_ptr<Query> parseQuery(std::string_view text) { return QueryParser(text).parse(); }
