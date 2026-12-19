# order-book-engine

[![CI](https://github.com/suhanix07/order-book-engine/actions/workflows/ci.yml/badge.svg)](https://github.com/suhanix07/order-book-engine/actions/workflows/ci.yml)

A limit order book and matching engine in C++20 with a write-ahead log, a lock-free input queue and a TCP server.

## What it does
- Price-time priority matching: limit orders, partial fills, cancels.
- The book is a sorted map of price levels, each holding a FIFO list of orders. A hash map from order ID to list position makes a cancel one lookup plus one erase.
- A lock-free SPSC queue passes orders from the network thread to the single engine thread, so the book needs no locks.
- A write-ahead log with CRC checksums. Recovery replays the log into an identical book and stops at a torn or corrupt record.
- A TCP server that accepts BUY, SELL, CANCEL and STATS lines.

## Results
Laptop, WSL2, -O2, 100k synthetic orders, fixed seed.

| | This engine | Naive baseline (flat vector, full scan) |
|---|---|---|
| Total time | 34-50 ms | ~3.3 s |
| p99 per order | 1.2-1.6 µs | 145-165 µs |
| p99.9 per order | 3.7-8 µs | 360-590 µs |

- Both books produce identical trades and volume on the same orders.
- Log durability: ~270 ops/s with fsync on every record, ~235k ops/s with fsync every 1000 records.
- TCP server end to end (network, log, matching): ~295k orders/s on loopback.
- Crash test: after kill -9, the server recovers all 100k orders with the same trades and volume.

## Build and run
    g++ -O2 -std=c++20 -pthread bench.cpp -o bench && ./bench 100000
    g++ -O2 -std=c++20 wal_test.cpp -o wal_test && ./wal_test
    g++ -O2 -std=c++20 -pthread server.cpp -o server && ./server 9000 server.wal
    g++ -O2 -std=c++20 loadgen.cpp -o loadgen && ./loadgen 9000 100000

## Limitations
- Synthetic random orders on one laptop; the per-order timer is included in the latency figures.
- Replay starts from the start of the log; there are no snapshots yet.
- Group commit can lose up to the last 999 records on power loss.
- The server handles one client at a time and does not acknowledge individual orders.
## Performance notes
I profiled the book with callgrind on 20k orders. About a third of all instructions were in malloc and free, so I tried a pool allocator (std::pmr). Measured with the benchmark it was about 30% slower, so I reverted it.

Two smaller changes did help: reserving space in the order-ID hash map up front, and doing one price-level lookup instead of two when a leftover order rests. Against the committed version (15 runs each, medians, two separate sessions), total time and median latency were about 15% lower. The tail percentiles (p99, p99.9) moved more between identical runs than the change did, so I make no claim about the tail.

Method: profile first, change one thing at a time, and compare before and after in the same session. Run-to-run noise on a laptop is 10-40% for tail latency.
