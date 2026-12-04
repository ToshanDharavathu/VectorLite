# VectorLite — persistent vector store

Educational C++ vector store. Version 2 integrates exact KD-tree search with contiguous storage, an ID hash index, checksummed binary write-ahead logging and shared/exclusive locking. See [v2 architecture, commands and limitations](v2/README.md). The original text-snapshot implementation and standalone KD-tree experiment remain in this repository for historical comparison.

## Build and reproduce v2
```sh
cmake -S v2 -B build-v2 -DCMAKE_BUILD_TYPE=Release
cmake --build build-v2
ctest --test-dir build-v2 --output-on-failure
./build-v2/vectorlite2 --bench
```

## Local benchmark (December 4, 2026)
Apple Silicon macOS, AppleClang 21, CMake Release. Synthetic uniform vectors; 2,000 records and 100 exact top-10 queries per dimension. Median microseconds:

| Dimension | Scan | KD-tree |
|---|---:|---:|
| 3 | 6.917 | 2.000 |
| 8 | 7.875 | 17.7295 |
| 32 | 22.417 | 34.8335 |

The index helps at 3D but loses to scan at 8D and 32D. Index rebuild and persistence costs are excluded. These are local measurements, not production performance claims. The integrated store test passed on macOS.

## Attribution
Initial implementations and v2 extension were AI-generated; the repository owner built, ran tests, reproduced measurements and published the code. Independent implementation contributions are not yet established.
