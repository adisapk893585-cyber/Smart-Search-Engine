#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

// A trie of every indexed word, for completing and correcting what users type.
class Vocabulary {
public:
    // frequency: how many documents contain the word. Used to rank suggestions.
    void add(const std::string& word, std::uint32_t frequency);

    // The most frequent words starting with prefix.
    std::vector<std::string> complete(const std::string& prefix, std::size_t limit) const;

    // The closest known word within maxDistance edits, preferring frequent
    // words among equals. Empty if there is none.
    std::string correct(const std::string& word, int maxDistance = 2) const;

private:
    struct Node {
        std::map<char, std::unique_ptr<Node>> children;
        std::uint32_t frequency = 0;  // 0: no word ends here
    };
    struct Best {
        int distance;
        std::uint32_t frequency;
        std::string word;
    };

    static void collect(const Node& node, std::string& word,
                        std::vector<std::pair<std::uint32_t, std::string>>& found);
    static void search(const Node& node, const std::string& target, const std::vector<int>& row,
                       std::string& word, Best& best);

    Node root_;
};
