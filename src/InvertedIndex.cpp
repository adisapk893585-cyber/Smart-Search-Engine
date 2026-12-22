#include "InvertedIndex.h"

#include "Tokenizer.h"

DocId InvertedIndex::addDocument(std::string_view text) {
    const auto doc = static_cast<DocId>(lengths_.size());
    std::uint32_t position = 0;
    for (auto& word : tokenize(text)) index_[std::move(word)].add(doc, position++);
    lengths_.push_back(position);
    totalWords_ += position;
    return doc;
}

const PostingList& InvertedIndex::find(const std::string& word) const {
    static const PostingList none;
    const auto it = index_.find(word);
    return it == index_.end() ? none : it->second;
}

double InvertedIndex::averageLength() const {
    return lengths_.empty() ? 0 : static_cast<double>(totalWords_) / static_cast<double>(lengths_.size());
}

PostingList InvertedIndex::phrase(const std::vector<std::string>& words) const {
    if (words.empty()) return {};
    PostingList matches = find(words[0]);  // positions of the first word

    for (std::uint32_t offset = 1; offset < words.size() && !matches.postings.empty(); ++offset) {
        const PostingList& next = find(words[offset]);
        PostingList kept;
        auto other = next.postings.begin();
        for (const Posting& match : matches.postings) {
            while (other != next.postings.end() && other->doc < match.doc) ++other;
            if (other == next.postings.end()) break;
            if (other->doc != match.doc) continue;

            // Keep starts where this word occurs exactly offset places later
            std::uint32_t at = other->begin;
            const std::uint32_t end = other->begin + other->count;
            for (std::uint32_t i = match.begin; i < match.begin + match.count; ++i) {
                const std::uint32_t start = matches.positions[i];
                while (at < end && next.positions[at] < start + offset) ++at;
                if (at == end) break;
                if (next.positions[at] == start + offset) kept.add(match.doc, start);
            }
        }
        matches = std::move(kept);
    }
    return matches;
}
