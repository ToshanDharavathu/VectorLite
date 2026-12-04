# VectorLite

An educational C++ embedded record store with exact vector similarity search. Initial implementation generated with ChatGPT as a learning scaffold; subsequent contributions should be documented in commits. No full SQL parser or approximate vector index is implemented.

## Build and test

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/vectorlite --bench
```

## Interactive example

Run `./build/vectorlite`, then enter:

```
INSERT 1 "apple" 1 0 0
INSERT 2 "banana" 0 1 0
SELECT ID 1
NEAREST 1 1 0 0
SAVE example.db
DELETE 1
LOAD example.db
SELECT ID 1
```

The default interactive vector dimension is three. Distance output is squared Euclidean distance. The ordered map provides logarithmic ID lookup. Exact top-k search scans all n vectors of dimension d and uses partial sorting, taking O(nd + n log k) for k >= 2 and O(n) auxiliary storage. Persistence uses text snapshots, not transactional storage.

## Benchmarks

`--bench` generates 32-dimensional synthetic vectors and runs 50 top-10 queries per dataset using a fixed seed. See BENCHMARKS.md for historical results. Run locally before citing results. Potential extensions: bounded top-k heap, approximate search, robust input validation and crash-safe persistence.
