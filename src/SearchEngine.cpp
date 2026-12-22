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
    bool changed = false;
    for (std::size_t i = 0; i < query.size();) {
        // Copy everything except words exactly as typed, so quotes and brackets survive
        const std::size_t start = i;
        while (i < query.size() && !tokenize(query.substr(i, 1)).empty()) ++i;
        if (i == start) {
            corrected += query[i++];
            continue;
        }
        const std::string typed = query.substr(start, i - start);
        const std::string word = tokenize(typed)[0];
        std::string better;
        if (typed != "AND" && typed != "OR" && typed != "NOT" && index_.find(word).postings.empty())
            better = vocabulary_.correct(word, word.size() <= 4 ? 1 : 2);
        changed |= !better.empty();
        corrected += better.empty() ? typed : better;
    }
    return changed ? corrected : "";
}

std::vector<std::string> SearchEngine::complete(const std::string& prefix, std::size_t limit) const {
    const auto words = tokenize(prefix);
    return words.size() == 1 ? vocabulary_.complete(words[0], limit) : std::vector<std::string>{};
}

std::string SearchEngine::snippet(DocId doc, const std::string& query, std::size_t width) const {
    const std::string& text = documents_[doc].text;
    const auto wanted = tokenize(query);
    std::size_t hit = 0;
    for (std::size_t i = 0; i < text.size();) {
        std::size_t end = i;
        while (end < text.size() && !tokenize(std::string_view(text).substr(end, 1)).empty()) ++end;
        if (end > i) {
            const auto word = tokenize(std::string_view(text).substr(i, end - i))[0];
            // Skip short words like "of", which say little about the match
            if (word.size() > 3 && std::find(wanted.begin(), wanted.end(), word) != wanted.end()) {
                hit = i;
                break;
            }
        }
        i = end + 1;
    }
    std::size_t start = hit > width / 4 ? hit - width / 4 : 0;
    while (start > 0 && text[start - 1] != ' ' && text[start - 1] != '\n') --start;
    std::string result = text.substr(start, width);
    std::replace_if(result.begin(), result.end(), [](char c) { return c == '\n' || c == '\r' || c == '\t'; }, ' ');
    return (start ? "..." : "") + result + (start + width < text.size() ? "..." : "");
}
