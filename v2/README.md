# VectorLite v2 — persistent vector store

An educational C++20 extension of the original VectorLite. The database and exact KD-tree now share the same contiguous vector storage and command interface. The existing v1 executable and benchmark remain unchanged. The repository owner reproduced both the original and v2 benchmark results locally.

## Reproduce
From the repository root:
```sh
cmake -S v2 -B build-v2 -DCMAKE_BUILD_TYPE=Release
cmake --build build-v2
ctest --test-dir build-v2 --output-on-failure
./build-v2/vectorlite2 --bench
```
The benchmark uses 2,000 synthetic uniform vectors at dimensions 3, 8 and 32, 100 queries each, exact top-10 agreement checks followed by warm-cache median timings. Index rebuilding is excluded from measured query latency. No real embedding dataset or process-memory measurement is included. WAL setup and fsync are excluded from query timings.

## Interactive demo
```sh
./build-v2/vectorlite2 demo.wal 3
```
Enter `INSERT 1 0 0 0`, `INSERT 2 1 1 1`, `SEARCH 2 0 0 0`, `SCAN 2 0 0 0`, `SIZE`, `DELETE 2`. Exit with Ctrl-D. Reopening the same WAL restores records. Search reports squared Euclidean distance and record ID, ordered by distance then ID.

## Architecture and limits
A hash map maps record IDs to slots in a contiguous array. Deletes swap the final record into the vacated slot. Mutations invalidate the exact KD-tree, which is rebuilt lazily under an exclusive lock; clean searches take a shared lock. A native-endian binary append-only log contains checksummed insert/delete records and fsync per mutation. Replay truncates an incomplete final record and rejects checksum failures. Single process and single Store instance per file only; no cross-process locking, transactions, compaction, snapshot migration, directory fsync or full power-loss durability guarantee. No protection against intentional corruption. A failed write or in-memory allocation requires reopening the store. v1 text snapshots are not compatible. The tests exercise exact search agreement, duplicate IDs, concurrent reader/writer access, truncated tail recovery and corruption rejection; they do not prove linearizability or crash consistency under all failures.

## Independent contribution exercise
Add a range-query command and tests against a simple brute-force oracle. Explain the locking and pruning invariants before committing your own changes.

## Reproduced results
Apple M2, 8 CPU cores, 8 GiB RAM, macOS 27.0 (26A428), Apple Clang 21.0.0. Measurements reproduced locally on December 4, 2026.

See [raw timings](mac_v2_results.csv).
