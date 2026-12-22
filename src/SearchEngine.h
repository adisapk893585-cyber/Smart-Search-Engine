#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "InvertedIndex.h"
#include "LRUCache.h"
#include "Query.h"
#include "Vocabulary.h"

enum class Ranking { BM25, TfIdf };

struct Result {
    DocId doc;
    double score;
    bool operator==(const Result& other) const { return doc == other.doc && score == other.score; }
};

struct SearchResponse {
    std::size_t matches = 0;      // documents matching, which may exceed results.size()
    std::vector<Result> results;  // best first
};

class SearchEngine {
public:
    explicit SearchEngine(Ranking ranking = Ranking::BM25, std::size_t cacheSize = 1000)
        : ranking_(ranking), cache_(cacheSize) {}

    void addDocument(std::string name, std::string text);

    // Adds every .txt file under the folder, in name order. Returns how many.
    std::size_t addFolder(const std::filesystem::path& folder);

    // Call once after adding documents, before searching.
    void finish();

    // Throws std::runtime_error if the query is invalid.
    SearchResponse search(const std::string& query, std::size_t limit = 10);

    // The query with unknown words corrected, or "" if nothing would change.
    std::string suggest(const std::string& query) const;
    std::vector<std::string> complete(const std::string& prefix, std::size_t limit = 10) const;

    // Text around the first query word that occurs in the document.
    std::string snippet(DocId doc, const std::string& query, std::size_t width = 160) const;

    const std::string& name(DocId doc) const { return documents_[doc].name; }
    const InvertedIndex& index() const { return index_; }
    std::uint64_t cacheHits() const { return hits_; }
    std::uint64_t cacheMisses() const { return misses_; }

private:
    struct Document {
        std::string name, text;
    };

    // Returns matching documents in id order, adding to scores_ on the way.
    std::vector<DocId> evaluate(const Query& query, bool scored);
    void addScores(const std::vector<Posting>& postings);

    Ranking ranking_;
    std::vector<Document> documents_;
    InvertedIndex index_;
    Vocabulary vocabulary_;
    std::vector<double> scores_;  // one per document, all zero between searches
    std::vector<DocId> touched_;  // documents whose score must be reset
    LRUCache<SearchResponse> cache_;
    std::uint64_t hits_ = 0, misses_ = 0;
};
