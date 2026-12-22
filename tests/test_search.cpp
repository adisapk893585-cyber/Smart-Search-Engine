#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/SearchEngine.h"
#include "../src/Tokenizer.h"

#define CHECK(x)                                                              \
    do {                                                                      \
        if (!(x)) {                                                           \
            std::cout << "FAILED " << __FILE__ << ":" << __LINE__ << ": " #x "\n"; \
            std::exit(1);                                                     \
        }                                                                     \
    } while (0)

using Names = std::vector<std::string>;

SearchEngine library() {
    SearchEngine e;
    e.addDocument("graph", "Graph traversal: BFS and DFS. A graph has nodes.");
    e.addDocument("tree", "A binary tree is a graph without cycles.");
    e.addDocument("sort", "Merge sort, quick sort; binary search needs sorted data.");
    e.addDocument("empty", "");
    e.finish();
    return e;
}

// Names of all matches, in document order
Names find(SearchEngine& e, const std::string& query) {
    auto results = e.search(query, 1000).results;
    std::sort(results.begin(), results.end(), [](const Result& a, const Result& b) { return a.doc < b.doc; });
    Names names;
    for (const auto& r : results) names.push_back(e.name(r.doc));
    return names;
}

void queries() {
    auto e = library();
    CHECK(find(e, "GRAPH") == (Names{"graph", "tree"}));
    CHECK(find(e, "graph merge") == (Names{"graph", "tree", "sort"}));
    CHECK(find(e, "graph AND binary") == Names{"tree"});
    CHECK(find(e, "graph NOT binary") == Names{"graph"});
    CHECK(find(e, "merge OR traversal") == (Names{"graph", "sort"}));
    CHECK(find(e, "merge OR graph AND binary") == (Names{"tree", "sort"}));    // AND first
    CHECK(find(e, "(merge OR graph) AND traversal") == Names{"graph"});
    CHECK(find(e, "traversal merge AND graph") == Names{"graph"});             // side by side first
    CHECK(find(e, "\"binary tree\"") == Names{"tree"});
    CHECK(find(e, "\"tree binary\"").empty());
    CHECK(find(e, "\"quick sort binary\"") == Names{"sort"});
    CHECK(find(e, "quick-sort") == Names{"sort"});
    CHECK(find(e, "unknown").empty());
    CHECK(find(e, "and").size() == 1);  // lowercase is an ordinary word
    for (const std::string bad : {"", "  ", "AND", "a AND", "OR b", "NOT a", "a AND OR b", "(a", "a)", "()", "\"a", "...",
                                  "a NOT NOT b"}) {
        bool threw = false;
        try { e.search(bad); } catch (const std::runtime_error&) { threw = true; }
        CHECK(threw);
    }
    bool threw = false;
    try { e.search(std::string(100000, '(')); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
}

void cachedResultsAreIdentical() {
    auto e = library();
    const auto first = e.search("graph");
    const auto second = e.search("graph");
    CHECK(first.results == second.results && first.matches == second.matches);
    CHECK(e.cacheHits() == 1 && e.cacheMisses() == 1);
    CHECK(e.search("graph", 1).results.size() == 1 && e.search("graph", 1).matches == 2);

    LRUCache<int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    CHECK(*cache.get("a") == 1);
    cache.put("c", 3);  // evicts b, the least recently used
    CHECK(!cache.get("b") && *cache.get("a") == 1 && *cache.get("c") == 3);
    cache.put("a", 9);
    CHECK(*cache.get("a") == 9 && *cache.get("c") == 3);
}

void suggestions() {
    auto e = library();
    CHECK(e.suggest("grahp") == "graph");
    CHECK(e.suggest("(grahp OR tree) NOT \"binray tree\"") == "(graph OR tree) NOT \"binary tree\"");
    CHECK(e.suggest("graph").empty());
    CHECK(e.suggest("zzzzzzzz").empty());
    CHECK(e.complete("s", 2) == (Names{"search", "sort"}));
    CHECK(e.complete("BIN") == Names{"binary"});
    CHECK(e.complete("zz").empty());
    CHECK(e.snippet(0, "traversal", 20).find("traversal") != std::string::npos);
    CHECK(e.snippet(3, "graph").empty());
}

void otherAlphabets() {
    CHECK(tokenize("Caf\u00e9 na\u00efve") == (Names{"caf\u00e9", "na\u00efve"}));
    CHECK(tokenize("\u201cquoted\u201d\u2014dash\u2026it\u2019s\u00a0ok") == (Names{"quoted", "dash", "it", "s", "ok"}));
    CHECK(tokenize("\u0917\u094d\u0930\u093e\u092b graph") == (Names{"\u0917\u094d\u0930\u093e\u092b", "graph"}));
    for (const std::string broken : {"\xE2", "\xE2\x80", "\xC2", "a\xC3", "\xFF\xFE"}) tokenize(broken);  // must not crash

    SearchEngine e;
    e.addDocument("menu", "The caf\u00e9 opens early.");
    e.addDocument("verb", "You can go.");
    e.finish();
    CHECK(find(e, "caf\u00e9") == Names{"menu"});
    CHECK(e.suggest("caf\u00e9").empty());
    CHECK(e.suggest("caf\u00e9 openz") == "caf\u00e9 opens");
    for (std::size_t width = 1; width < 30; ++width) {  // never ends inside the two-byte letter
        const auto s = e.snippet(0, "x", width);
        const auto at = s.find('\xC3');
        CHECK(at == std::string::npos || (at + 1 < s.size() && s[at + 1] == '\xA9'));
    }
}

int editDistance(const std::string& a, const std::string& b) {
    std::vector<std::vector<int>> d(a.size() + 1, std::vector<int>(b.size() + 1));
    for (std::size_t i = 0; i <= a.size(); ++i)
        for (std::size_t j = 0; j <= b.size(); ++j)
            d[i][j] = i == 0 ? static_cast<int>(j) : j == 0 ? static_cast<int>(i)
                : std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + (a[i - 1] != b[j - 1])});
    return d[a.size()][b.size()];
}

// The pruned trie search must find what checking every word finds.
void correctionMatchesBruteForce() {
    std::mt19937 rng(4);
    auto word = [&] {
        std::string w(1 + rng() % 7, 'a');
        for (char& c : w) c = static_cast<char>('a' + rng() % 4);
        return w;
    };
    Vocabulary v;
    std::map<std::string, std::uint32_t> all;
    for (int i = 0; i < 400; ++i) {
        const auto w = word();
        all[w] = 1 + rng() % 5;
        v.add(w, all[w]);
    }
    for (int i = 0; i < 3000; ++i) {
        const auto target = word();
        int bestDistance = 3;
        std::uint32_t bestFrequency = 0;
        for (const auto& [w, f] : all) {
            const int d = editDistance(target, w);
            if (d < bestDistance || (d == bestDistance && f > bestFrequency)) bestDistance = d, bestFrequency = f;
        }
        const auto got = v.correct(target);
        if (bestDistance == 3) CHECK(got.empty());
        else CHECK(editDistance(target, got) == bestDistance && all.at(got) == bestFrequency);
    }
}

// A slow, obvious implementation: check every document directly.
struct Oracle {
    std::vector<std::vector<std::string>> docs;

    int count(std::size_t doc, const std::vector<std::string>& phrase) const {
        int n = 0;
        for (std::size_t i = 0; i + phrase.size() <= docs[doc].size(); ++i)
            n += std::equal(phrase.begin(), phrase.end(), docs[doc].begin() + static_cast<std::ptrdiff_t>(i));
        return n;
    }
    bool matches(const Query& q, std::size_t doc) const {
        switch (q.kind) {
            case Query::Kind::Phrase: return count(doc, q.words) > 0;
            case Query::Kind::And: return matches(*q.left, doc) && matches(*q.right, doc);
            case Query::Kind::Or: return matches(*q.left, doc) || matches(*q.right, doc);
            default: return matches(*q.left, doc) && !matches(*q.right, doc);
        }
    }
    double score(const Query& q, std::size_t doc) const {
        if (q.kind != Query::Kind::Phrase)
            return score(*q.left, doc) + (q.kind == Query::Kind::Not ? 0 : score(*q.right, doc));
        double df = 0, total = 0;
        for (std::size_t d = 0; d < docs.size(); ++d) df += count(d, q.words) > 0, total += static_cast<double>(docs[d].size());
        const double n = static_cast<double>(docs.size()), tf = count(doc, q.words);
        const double relative = static_cast<double>(docs[doc].size()) / (total / n);
        return std::log(1 + (n - df + 0.5) / (df + 0.5)) * tf * 2.2 / (tf + 1.2 * (0.25 + 0.75 * relative));
    }
};

std::string randomQuery(std::mt19937& rng, int depth) {
    auto word = [&] { return std::string(1, static_cast<char>('a' + rng() % 8)); };
    if (depth == 0 || rng() % 4 == 0) {
        if (rng() % 3) return word();
        std::string phrase = "\"" + word();
        for (unsigned i = rng() % 3; i > 0; --i) phrase += " " + word();
        return phrase + "\"";
    }
    const char* joins[] = {" AND ", " OR ", " NOT ", " "};
    return "(" + randomQuery(rng, depth - 1) + joins[rng() % 4] + randomQuery(rng, depth - 1) + ")";
}

void randomQueriesMatchOracle() {
    std::mt19937 rng(9);
    for (int round = 0; round < 20; ++round) {
        SearchEngine e(Ranking::BM25, 0);
        Oracle oracle;
        for (int d = 0; d < 40; ++d) {
            std::string text;
            for (unsigned i = rng() % 25; i > 0; --i) text += std::string(1, static_cast<char>('a' + rng() % 8)) + " ";
            oracle.docs.push_back(tokenize(text));
            e.addDocument(std::to_string(d), text);
        }
        e.finish();
        for (int i = 0; i < 300; ++i) {
            const auto text = randomQuery(rng, 3);
            const auto query = parseQuery(text);
            const auto response = e.search(text, 1000);
            std::size_t expected = 0;
            for (std::size_t d = 0; d < oracle.docs.size(); ++d) expected += oracle.matches(*query, d);
            CHECK(response.matches == expected && response.results.size() == expected);
            for (std::size_t r = 0; r < response.results.size(); ++r) {
                const auto& result = response.results[r];
                CHECK(oracle.matches(*query, result.doc));
                CHECK(std::abs(oracle.score(*query, result.doc) - result.score) < 1e-9);
                CHECK(r == 0 || response.results[r - 1].score >= result.score);
            }
            const auto top = e.search(text, 5).results;  // the short list is the start of the full one
            CHECK(std::equal(top.begin(), top.end(), response.results.begin()));
        }
    }
}

int main() {
    queries();
    cachedResultsAreIdentical();
    suggestions();
    otherAlphabets();
    correctionMatchesBruteForce();
    randomQueriesMatchOracle();
    std::cout << "All tests passed\n";
}
