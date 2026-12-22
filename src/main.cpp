#include <chrono>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

#include "SearchEngine.h"

namespace {

using Clock = std::chrono::steady_clock;

double milliseconds(Clock::time_point since) {
    return std::chrono::duration<double, std::milli>(Clock::now() - since).count();
}

void help() {
    std::cout << "Type words to search. Also:\n"
                 "  graph AND tree       both            graph NOT tree     first but not second\n"
                 "  graph OR tree        either          \"merge sort\"       exact phrase\n"
                 "  (a OR b) AND c       grouping\n"
                 "  :complete <prefix>   :stats   :export <file.csv>   :help   :quit\n";
}

std::string csvField(const std::string& text) {
    std::string field = "\"";
    for (const char ch : text) field += ch == '"' ? std::string("\"\"") : std::string(1, ch);
    return field + "\"";
}

}  // namespace

int main(int argc, char** argv) {
    SearchEngine engine;
    try {
        const std::string folder = argc > 1 ? argv[1] : "data/Documents";
        const auto start = Clock::now();
        const std::size_t count = engine.addFolder(folder);
        engine.finish();
        std::cout << "Indexed " << count << " documents in " << std::fixed << std::setprecision(1)
                  << milliseconds(start) << " ms\n";
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return 1;
    }
    help();

    std::string line, lastQuery;
    SearchResponse last;
    while (std::cout << "\n> " << std::flush && std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") == std::string::npos) continue;
        const std::size_t space = line.find(' ');
        const std::string command = line.substr(0, space);
        const std::string argument = space == std::string::npos ? "" : line.substr(space + 1);

        if (command == ":quit") break;
        if (command == ":help") {
            help();
        } else if (command == ":complete") {
            for (const auto& word : engine.complete(argument)) std::cout << word << "\n";
        } else if (command == ":stats") {
            const auto& index = engine.index();
            std::cout << "Documents      " << index.documentCount() << "\nUnique words   " << index.words().size()
                      << "\nTotal words    " << index.totalWords() << "\nAverage length " << index.averageLength()
                      << "\nCache          " << engine.cacheHits() << " hits, " << engine.cacheMisses() << " misses\n";
        } else if (command == ":export") {
            std::ofstream out(argument);
            out << "rank,document,score,query\n";
            int rank = 1;
            for (const auto& r : last.results)
                out << rank++ << ',' << csvField(engine.name(r.doc)) << ',' << r.score << ',' << csvField(lastQuery) << '\n';
            out.close();
            std::cout << (out ? "Saved " + std::to_string(last.results.size()) + " results\n" : "Cannot write that file\n");
        } else if (command[0] == ':') {
            std::cout << "Unknown command. Try :help\n";
        } else {
            try {
                const auto start = Clock::now();
                last = engine.search(line);
                lastQuery = line;
                if (last.matches == 0) {
                    if (const auto better = engine.suggest(line); !better.empty()) {
                        std::cout << "No results. Showing results for: " << better << "\n";
                        last = engine.search(better);
                        lastQuery = better;
                    }
                }
                std::cout << last.matches << " results in " << std::setprecision(3) << milliseconds(start) << " ms\n";
                int rank = 1;
                for (const auto& r : last.results)
                    std::cout << "\n" << rank++ << ". " << engine.name(r.doc) << "  (" << r.score << ")\n   "
                              << engine.snippet(r.doc, lastQuery) << "\n";
            } catch (const std::exception& error) {
                std::cout << "Error: " << error.what() << "\n";
            }
        }
    }
}
