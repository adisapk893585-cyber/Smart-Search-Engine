#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

using DocId = std::uint32_t;

// One word in one document. Its positions are positions[begin, begin + count)
// in the list below.
struct Posting {
    DocId doc;
    std::uint32_t begin;
    std::uint32_t count;
};

// Everywhere a word occurs. Two flat arrays rather than one small array per
// document: fewer allocations, less memory, and faster to walk.
struct PostingList {
    std::vector<Posting> postings;
    std::vector<std::uint32_t> positions;

    void add(DocId doc, std::uint32_t position) {
        if (postings.empty() || postings.back().doc != doc)
            postings.push_back({doc, static_cast<std::uint32_t>(positions.size()), 0});
        ++postings.back().count;
        positions.push_back(position);
    }
};

// Maps each word to its postings. Postings stay sorted by document because
// documents are added in order, so lists can be combined by merging.
class InvertedIndex {
public:
    // Returns the id of the new document: 0, 1, 2, ...
    DocId addDocument(std::string_view text);

    // Empty if no document contains the word.
    const PostingList& find(const std::string& word) const;

    // Documents containing the words next to each other, in order.
    PostingList phrase(const std::vector<std::string>& words) const;

    std::size_t documentCount() const { return lengths_.size(); }
    std::uint32_t documentLength(DocId doc) const { return lengths_[doc]; }
    double averageLength() const;
    std::uint64_t totalWords() const { return totalWords_; }
    const std::unordered_map<std::string, PostingList>& words() const { return index_; }

private:
    std::unordered_map<std::string, PostingList> index_;
    std::vector<std::uint32_t> lengths_;
    std::uint64_t totalWords_ = 0;
};
