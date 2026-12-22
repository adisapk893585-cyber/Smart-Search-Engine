# Smart Search Engine

![tests](https://github.com/adisapk893585-cyber/Smart-Search-Engine/actions/workflows/test.yml/badge.svg)

A full-text search engine in C++17, using only the standard library.

- **BM25 ranking**, scoring 40% higher than TF-IDF on a standard research dataset
- **Query language:** `AND`, `OR`, `NOT`, brackets and exact phrases
- **Fast:** about 1 ms for a typical two-word search over 100,000 documents
- **Spelling correction and autocomplete** from a trie
- **LRU cache** for repeated searches

## Build and run

```bash
g++ -std=c++17 -O2 src/*.cpp -o SearchEngine
./SearchEngine path/to/folder      # indexes every .txt file inside
```

Without a folder it uses the small samples in `data/Documents`. With `make` on Linux, macOS or WSL: `make test`, `make bench`, `make evaluate`.

## Searching

| Type | To find |
|---|---|
| `graph traversal` | Documents with either word, best first |
| `graph AND traversal` | Both words |
| `graph NOT tree` | The first but not the second |
| `"merge sort"` | The exact phrase |
| `(bfs OR dfs) AND graph` | Brackets group |

`AND` and `NOT` bind tighter than `OR`, and must be in capitals. If nothing matches, the spelling is corrected and searched again. Other commands: `:complete`, `:stats`, `:export`, `:help`, `:quit`.

## Design

```
documents -> Tokenizer -> InvertedIndex (word -> documents and positions)
                               |
query -> Query parser -> evaluate by merging sorted lists -> BM25 -> best 10
```

- **Positional index.** Each word stores where it occurs, so phrases are found without rereading documents.
- **Sorted lists.** Documents are indexed in order, so `AND`, `OR` and `NOT` are linear merges.
- **Spelling.** Words sharing a prefix share the edit-distance work, and a trie branch is skipped once it cannot beat the best match.

## Ranking quality

Measured on the [Cranfield collection](https://github.com/oussbenk/cranfield-trec-dataset): 1,400 abstracts and 225 questions with expert relevance judgements. Higher is better. Run it with `make evaluate`.

| Ranking | MAP | nDCG@10 | Precision@10 |
|---|---:|---:|---:|
| TF-IDF | 0.192 | 0.252 | 0.156 |
| **BM25** | **0.269** | **0.349** | **0.216** |

BM25 uses the usual defaults (k1 = 1.2, b = 0.75), not values tuned to this dataset.

## Speed

Synthetic documents of 100 words with realistic word frequencies, cache off, on a 2.3 GHz Xeon cloud VM.

| Documents | Time to index | Two words, p50 / p99 | Phrase, p50 / p99 |
|---:|---:|---:|---:|
| 1,000 | 0.03 s | 0.01 / 0.04 ms | 0.001 / 0.06 ms |
| 10,000 | 0.4 s | 0.10 / 0.58 ms | 0.01 / 0.64 ms |
| 100,000 | 2.1 s | 1.08 / 5.82 ms | 0.08 / 4.83 ms |

## Tests

- 6,000 random queries compared with a simple version that checks every document: matches and scores must agree
- 3,000 spelling corrections compared with checking every word
- All tests run under AddressSanitizer and UBSan

## Limits

- The index lives in memory and is rebuilt at each start
- Only A-Z ignore capitals; accented letters must match exactly
- No stemming: `sort` does not match `sorting`

## Author

**Aditya Kumar**, IIT Kharagpur
