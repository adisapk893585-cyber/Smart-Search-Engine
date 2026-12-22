#include "SearchEngine.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <stdexcept>

#include "Tokenizer.h"

void SearchEngine::addDocument(std::string name, std::string text) {
    index_.addDocument(text);
    documents_.push_back({std::move(name), std::move(text)});
}

std::size_t SearchEngine::addFolder(const std::filesystem::path& folder) {
    namespace fs = std::filesystem;
    std::vector<fs::path> paths;
    for (const auto& entry : fs::recursive_directory_iterator(folder))
        if (entry.is_regular_file() && entry.path().extension() == ".txt") paths.push_back(entry.path());
    std::sort(paths.begin(), paths.end());  // directory order differs between systems

    for (const auto& path : paths) {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("Cannot read " + path.string());
        addDocument(path.lexically_relative(folder).generic_string(),
                    std::string(std::istreambuf_iterator<char>(in), {}));
    }
    return paths.size();
}

void SearchEngine::finish() {
    for (const auto& [word, list] : index_.words())
        vocabulary_.add(word, static_cast<std::uint32_t>(list.postings.size()));
    scores_.assign(documents_.size(), 0);
}

void SearchEngine::addScores(const std::vector<Posting>& postings) {
    const double n = static_cast<double>(index_.documentCount());
    const double df = static_cast<double>(postings.size());
    const double average = index_.averageLength();
    constexpr double k1 = 1.2, b = 0.75;  // the usual defaults

    for (const Posting& posting : postings) {
        const double tf = posting.count;
        const double length = index_.documentLength(posting.doc);
        double score;
        if (ranking_ == Ranking::BM25) {
            // Repeats count less and less, and long documents are penalised gently
            const double idf = std::log(1 + (n - df + 0.5) / (df + 0.5));
            score = idf * tf * (k1 + 1) / (tf + k1 * (1 - b + b * length / average));
        } else {
            score = tf / length * (std::log((n + 1) / (df + 1)) + 1);
        }
        if (scores_[posting.doc] == 0) touched_.push_back(posting.doc);
        scores_[posting.doc] += score;
    }
}

std::vector<DocId> SearchEngine::evaluate(const Query& query, bool scored) {
    std::vector<DocId> result;
    if (query.kind == Query::Kind::Phrase) {
        auto use = [&](const std::vector<Posting>& postings) {
            if (scored) addScores(postings);
            for (const Posting& posting : postings) result.push_back(posting.doc);
        };
        if (query.words.size() == 1) use(index_.find(query.words[0]).postings);  // avoids a copy
        else use(index_.phrase(query.words).postings);
        return result;
    }

    const auto left = evaluate(*query.left, scored);
    // Words after NOT decide what matches but must not raise any score
    const auto right = evaluate(*query.right, scored && query.kind != Query::Kind::Not);
    auto out = std::back_inserter(result);
    switch (query.kind) {
        case Query::Kind::And: std::set_intersection(left.begin(), left.end(), right.begin(), right.end(), out); break;
        case Query::Kind::Or: std::set_union(left.begin(), left.end(), right.begin(), right.end(), out); break;
        default: std::set_difference(left.begin(), left.end(), right.begin(), right.end(), out);
    }
    return result;
}

SearchResponse SearchEngine::search(const std::string& query, std::size_t limit) {
    const std::string key = std::to_string(limit) + ' ' + query;
    if (const SearchResponse* cached = cache_.get(key)) {
        ++hits_;
        return *cached;
    }
    const auto parsed = parseQuery(query);
    ++misses_;

    SearchResponse response;
    const auto matches = evaluate(*parsed, true);
    response.matches = matches.size();
    for (const DocId doc : matches) response.results.push_back({doc, scores_[doc]});
    for (const DocId doc : touched_) scores_[doc] = 0;
    touched_.clear();

    // Only the best few need sorting: O(n log limit), not O(n log n)
    const std::size_t count = std::min(limit, response.results.size());
    std::partial_sort(response.results.begin(), response.results.begin() + static_cast<std::ptrdiff_t>(count),
                      response.results.end(), [](const Result& a, const Result& b) {
                          return a.score != b.score ? a.score > b.score : a.doc < b.doc;
                      });
    response.results.resize(count);
    cache_.put(key, response);
    return response;
}

std::string SearchEngine::suggest(const std::string& query) const {
    std::string corrected;
    std::size_t copied = 0;  // everything between words is kept as typed
    bool changed = false;
    for (const Token& token : tokenizeWithPositions(query)) {
        const std::string typed = query.substr(token.begin, token.end - token.begin);
        if (typed == "AND" || typed == "OR" || typed == "NOT" || !index_.find(token.word).postings.empty()) continue;
        const std::string better = vocabulary_.correct(token.word, token.word.size() <= 4 ? 1 : 2);
        if (better.empty()) continue;
        corrected += query.substr(copied, token.begin - copied) + better;
        copied = token.end;
        changed = true;
    }
    return changed ? corrected + query.substr(copied) : "";
}

std::vector<std::string> SearchEngine::complete(const std::string& prefix, std::size_t limit) const {
    const auto words = tokenize(prefix);
    return words.size() == 1 ? vocabulary_.complete(words[0], limit) : std::vector<std::string>{};
}

std::string SearchEngine::snippet(DocId doc, const std::string& query, std::size_t width) const {
    const std::string& text = documents_[doc].text;
    const auto wanted = tokenize(query);
    std::size_t hit = 0;
    for (const Token& token : tokenizeWithPositions(text)) {
        // Skip short words like "of", which say little about the match
        if (token.word.size() > 3 && std::find(wanted.begin(), wanted.end(), token.word) != wanted.end()) {
            hit = token.begin;
            break;
        }
    }
    std::size_t start = hit > width / 4 ? hit - width / 4 : 0;
    while (start > 0 && text[start - 1] != ' ' && text[start - 1] != '\n') --start;
    std::size_t end = std::min(text.size(), start + width);
    // Do not cut a multi-byte character in half
    while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) ++end;
    std::string result = text.substr(start, end - start);
    std::replace_if(result.begin(), result.end(), [](char c) { return c == '\n' || c == '\r' || c == '\t'; }, ' ');
    return (start ? "..." : "") + result + (end < text.size() ? "..." : "");
}
