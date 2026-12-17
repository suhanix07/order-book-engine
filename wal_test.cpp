#define BENCH
#include "book.cpp"
#include "wal.h"
#include <random>
#include <chrono>
#include <sstream>
#include <filesystem>

struct R { int type, id, price, qty; };

vector<R> gen(int n){
    mt19937 rng(7);
    vector<R> ops; ops.reserve(n);
    int nextId = 1;
    for(int i = 0; i < n; i++){
        if(rng() % 100 < 30 && nextId > 1)
            ops.push_back({2, (int)(rng() % (nextId - 1)) + 1, 0, 0});
        else if(rng() % 2)
            ops.push_back({0, nextId++, 950 + (int)(rng() % 56), 1 + (int)(rng() % 100)});
        else
            ops.push_back({1, nextId++, 995 + (int)(rng() % 56), 1 + (int)(rng() % 100)});
    }
    return ops;
}

void applyRec(OrderBook& b, int type, int id, int price, int qty){
    if(type == 0) b.matchBuy(id, price, qty);
    else if(type == 1) b.matchSell(id, price, qty);
    else b.cancel(id);
}

string dump(const OrderBook& b){
    ostringstream s;
    for(const auto& lv : b.asks){
        s << "A" << lv.first << ":";
        for(const auto& o : lv.second) s << o.id << "/" << o.qty << " ";
        s << "\n";
    }
    for(const auto& lv : b.bids){
        s << "B" << lv.first << ":";
        for(const auto& o : lv.second) s << o.id << "/" << o.qty << " ";
        s << "\n";
    }
    return s.str();
}

OrderBook buildFirst(const vector<R>& ops, int count){
    OrderBook b; b.verbose = false;
    for(int i = 0; i < count; i++) applyRec(b, ops[i].type, ops[i].id, ops[i].price, ops[i].qty);
    return b;
}

OrderBook recoverFrom(const char* path, size_t& n){
    OrderBook b; b.verbose = false;
    n = walReplay(path, [&](const WalRecord& r){ applyRec(b, r.type, r.id, r.price, r.qty); });
    return b;
}

double appendRate(int n, size_t syncEvery){
    const char* p = "wal_rate.log";
    std::remove(p);
    double rate;
    {
        Wal w(p, syncEvery);
        auto t0 = chrono::steady_clock::now();
        for(int i = 0; i < n; i++) w.append(0, i, 1000, 10);
        w.sync();
        auto t1 = chrono::steady_clock::now();
        rate = n / chrono::duration<double>(t1 - t0).count();
    }
    std::remove(p);
    return rate;
}

int main(){
    const int N = 100000;
    const char* path = "wal_test.log";
    auto ops = gen(N);
    std::remove(path);

    // T1: log first, then apply. Then "crash" and recover into a fresh book.
    OrderBook live; live.verbose = false;
    {
        Wal wal(path, 1000);
        for(const auto& r : ops){
            wal.append(r.type, r.id, r.price, r.qty);
            applyRec(live, r.type, r.id, r.price, r.qty);
        }
        wal.sync();
    }
    size_t n1;
    OrderBook rec1 = recoverFrom(path, n1);
    bool same = dump(live) == dump(rec1) && live.trades == rec1.trades && live.volume == rec1.volume;
    cout << "T1 recovery: " << (n1 == N && same ? "PASS" : "FAIL") << " (replayed " << n1 << ")\n";

    // T2: crash in the middle of writing the last record (torn write).
    filesystem::resize_file(path, filesystem::file_size(path) - 7);
    size_t n2;
    OrderBook rec2 = recoverFrom(path, n2);
    cout << "T2 torn write: " << (n2 == N - 1 && dump(rec2) == dump(buildFirst(ops, N - 1)) ? "PASS" : "FAIL")
         << " (replayed " << n2 << ")\n";

    // T3: one record's bytes are corrupted; replay must stop right before it.
    const int k = 50000;
    {
        FILE* f = fopen(path, "r+b");
        fseek(f, (long)k * (long)sizeof(WalRecord) + 4, SEEK_SET);
        int c = fgetc(f);
        fseek(f, -1, SEEK_CUR);
        fputc(c ^ 0xFF, f);
        fclose(f);
    }
    size_t n3;
    OrderBook rec3 = recoverFrom(path, n3);
    cout << "T3 corrupt record: " << (n3 == (size_t)k && dump(rec3) == dump(buildFirst(ops, k)) ? "PASS" : "FAIL")
         << " (replayed " << n3 << ")\n";

    // T4: what durability costs.
    cout << "append, fsync every record:   " << (long long)appendRate(5000, 1) << " ops/s\n";
    cout << "append, fsync every 1000:     " << (long long)appendRate(100000, 1000) << " ops/s\n";
}