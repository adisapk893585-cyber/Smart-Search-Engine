#include "Vocabulary.h"

#include <algorithm>
#include <numeric>

void Vocabulary::add(const std::string& word, std::uint32_t frequency) {
    Node* node = &root_;
    for (const char ch : word) {
        auto& child = node->children[ch];
        if (!child) child = std::make_unique<Node>();
        node = child.get();
    }
    node->frequency = frequency;
}

std::vector<std::string> Vocabulary::complete(const std::string& prefix, std::size_t limit) const {
    const Node* node = &root_;
    for (const char ch : prefix) {
        const auto it = node->children.find(ch);
        if (it == node->children.end()) return {};
        node = it->second.get();
    }
    std::vector<std::pair<std::uint32_t, std::string>> found;
    std::string word = prefix;
    collect(*node, word, found);

    const std::size_t count = std::min(limit, found.size());
    std::partial_sort(found.begin(), found.begin() + static_cast<std::ptrdiff_t>(count), found.end(),
                      [](const auto& a, const auto& b) {
                          return a.first != b.first ? a.first > b.first : a.second < b.second;
                      });
    std::vector<std::string> words;
    for (std::size_t i = 0; i < count; ++i) words.push_back(std::move(found[i].second));
    return words;
}

void Vocabulary::collect(const Node& node, std::string& word,
                         std::vector<std::pair<std::uint32_t, std::string>>& found) {
    if (node.frequency) found.emplace_back(node.frequency, word);
    for (const auto& [ch, child] : node.children) {
        word.push_back(ch);
        collect(*child, word, found);
        word.pop_back();
    }
}

std::string Vocabulary::correct(const std::string& word, int maxDistance) const {
    std::vector<int> row(word.size() + 1);
    std::iota(row.begin(), row.end(), 0);
    Best best{maxDistance, 0, ""};
    std::string current;
    search(root_, word, row, current, best);
    return best.word;
}

// Levenshtein distance, sharing work between words with a common prefix: each
// trie node computes one row of the usual table from its parent's row. Row
// values never fall below the row's minimum further down, so whole branches
// are skipped once that minimum exceeds the best distance so far.
void Vocabulary::search(const Node& node, const std::string& target, const std::vector<int>& row,
                        std::string& word, Best& best) {
    const int distance = row.back();
    if (node.frequency && (distance < best.distance ||
                           (distance == best.distance && node.frequency > best.frequency)))
        best = {distance, node.frequency, word};

    for (const auto& [ch, child] : node.children) {
        std::vector<int> next(row.size());
        next[0] = row[0] + 1;
        for (std::size_t i = 1; i < row.size(); ++i)
            next[i] = std::min({next[i - 1] + 1, row[i] + 1, row[i - 1] + (target[i - 1] != ch)});
        if (*std::min_element(next.begin(), next.end()) > best.distance) continue;
        word.push_back(ch);
        search(*child, target, next, word, best);
        word.pop_back();
    }
}
