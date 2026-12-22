// Speed on synthetic documents. Word frequencies follow Zipf's law, as in real
// text: a few words are very common and most are rare. The cache is off.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

#include "../src/SearchEngine.h"

using Clock = std::chrono::steady_clock;

int main() {
    constexpr std::size_t vocabulary = 100000;
    std::vector<double> cumulative(vocabulary);
    double sum = 0;
    for (std::size_t i = 0; i < vocabulary; ++i) cumulative[i] = sum += 1 / static_cast<double>(i + 1);
    std::mt19937 rng(1);
    std::uniform_real_distribution<double> uniform(0, sum);
    auto word = [&] {
        const auto rank = std::lower_bound(cumulative.begin(), cumulative.end(), uniform(rng)) - cumulative.begin();
        return "w" + std::to_string(std::min<std::ptrdiff_t>(rank, vocabulary - 1));
    };

    std::printf("%10s %12s %22s %22s %22s\n", "documents", "index (s)", "2 words p50/p99 (ms)", "AND p50/p99 (ms)",
                "phrase p50/p99 (ms)");
    for (const int documents : {1000, 10000, 100000}) {
        SearchEngine engine(Ranking::BM25, 0);
        std::vector<std::string> texts(static_cast<std::size_t>(documents));
        for (auto& text : texts)
            for (int i = 0; i < 100; ++i) text += word() + " ";
        const auto start = Clock::now();
        for (auto& text : texts) engine.addDocument("doc", std::move(text));
        engine.finish();
        std::printf("%10d %12.2f", documents, std::chrono::duration<double>(Clock::now() - start).count());

        for (const int kind : {0, 1, 2}) {
            std::vector<double> times;
            for (int i = 0; i < 1000; ++i) {
                const auto a = word(), b = word();
                const auto query = kind == 0 ? a + " " + b : kind == 1 ? a + " AND " + b : "\"" + a + " " + b + "\"";
                const auto t = Clock::now();
                engine.search(query);
                times.push_back(std::chrono::duration<double, std::milli>(Clock::now() - t).count());
            }
            std::sort(times.begin(), times.end());
            std::printf("        %6.3f / %6.3f", times[500], times[990]);
        }
        std::printf("\n");
    }
}
