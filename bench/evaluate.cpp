// Measures ranking quality on the Cranfield collection: 1,400 aeronautics
// abstracts and 225 questions, with experts' judgements of which documents
// answer each question. Usage: evaluate <folder>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/SearchEngine.h"
#include "../src/Tokenizer.h"

std::string readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot read " + path);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

// Everything between <tag> and </tag>, in order
std::vector<std::string> between(const std::string& text, const std::string& tag) {
    const std::string open = "<" + tag + ">", close = "</" + tag + ">";
    std::vector<std::string> found;
    for (std::size_t at = 0; (at = text.find(open, at)) != std::string::npos;) {
        at += open.size();
        const std::size_t end = text.find(close, at);
        if (end == std::string::npos) throw std::runtime_error("Missing " + close);
        found.push_back(text.substr(at, end - at));
        at = end;
    }
    return found;
}

int main(int argc, char** argv) try {
    const std::string folder = argc > 1 ? argv[1] : "data/cranfield";
    const auto numbers = between(readFile(folder + "/cran.all.1400.xml"), "docno");
    const auto texts = between(readFile(folder + "/cran.all.1400.xml"), "text");
    const auto questions = between(readFile(folder + "/cran.qry.xml"), "title");
    if (numbers.size() != texts.size() || texts.empty()) throw std::runtime_error("Unexpected file format");

    // Judgements refer to questions by their place in the file, not by the
    // number printed beside them. Grades above zero mean relevant.
    std::vector<std::set<std::string>> relevant(questions.size() + 1);
    std::istringstream judgements(readFile(folder + "/cranqrel.trec.txt"));
    std::size_t question;
    std::string unused, doc;
    for (int grade; judgements >> question >> unused >> doc >> grade;)
        if (grade > 0) relevant.at(question).insert(doc);

    std::printf("%zu documents, %zu questions\n\n%-8s %8s %8s %8s\n", texts.size(), questions.size(), "Ranking", "MAP",
                "nDCG@10", "P@10");
    for (const Ranking ranking : {Ranking::TfIdf, Ranking::BM25}) {
        SearchEngine engine(ranking);
        for (std::size_t i = 0; i < texts.size(); ++i) {
            std::string id = tokenize(numbers[i]).at(0);
            engine.addDocument(id, texts[i]);
        }
        engine.finish();

        double map = 0, ndcg = 0, precision = 0;
        int asked = 0;
        for (std::size_t q = 1; q <= questions.size(); ++q) {
            if (relevant[q].empty()) continue;
            ++asked;
            std::string words;
            for (const auto& word : tokenize(questions[q - 1])) words += word + " ";
            const auto results = engine.search(words, texts.size()).results;

            double found = 0, averagePrecision = 0, gain = 0, ideal = 0;
            for (std::size_t i = 0; i < results.size(); ++i) {
                if (!relevant[q].count(engine.name(results[i].doc))) continue;
                averagePrecision += ++found / static_cast<double>(i + 1);
                if (i < 10) gain += 1 / std::log2(static_cast<double>(i) + 2), precision += 0.1;
            }
            for (std::size_t i = 0; i < std::min<std::size_t>(10, relevant[q].size()); ++i)
                ideal += 1 / std::log2(static_cast<double>(i) + 2);
            map += averagePrecision / static_cast<double>(relevant[q].size());
            ndcg += gain / ideal;
        }
        std::printf("%-8s %8.3f %8.3f %8.3f\n", ranking == Ranking::BM25 ? "BM25" : "TF-IDF", map / asked, ndcg / asked,
                    precision / asked);
    }
} catch (const std::exception& error) {
    std::fprintf(stderr, "Error: %s\n", error.what());
    return 1;
}
