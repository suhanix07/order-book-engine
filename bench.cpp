#define BENCH
#include "book.cpp"
#include <vector>
#include <chrono>
#include <random>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <thread>
#include "spsc_queue.h"
class NaiveBook {
public:
    bool verbose = false;
    long long trades = 0, volume = 0;
    vector<Order> asks, bids;

    void matchBuy(int id, int price, int qty){
        while(qty > 0){
            int best = -1;
            for(int i = 0; i < (int)asks.size(); i++)
                if(best == -1 || asks[i].price < asks[best].price) best = i;
            if(best == -1 || asks[best].price > price) break;
            int tq = min(qty, asks[best].qty);
            trades++; volume += tq; qty -= tq; asks[best].qty -= tq;
            if(asks[best].qty == 0) asks.erase(asks.begin() + best);
        }
        if(qty > 0) bids.push_back({id, price, qty});
    }
    void matchSell(int id, int price, int qty){
        while(qty > 0){
            int best = -1;
            for(int i = 0; i < (int)bids.size(); i++)
                if(best == -1 || bids[i].price > bids[best].price) best = i;
            if(best == -1 || bids[best].price < price) break;
            int tq = min(qty, bids[best].qty);
            trades++; volume += tq; qty -= tq; bids[best].qty -= tq;
            if(bids[best].qty == 0) bids.erase(bids.begin() + best);
        }
        if(qty > 0) asks.push_back({id, price, qty});
    }
    bool cancel(int id){
        for(int i = 0; i < (int)asks.size(); i++)
            if(asks[i].id == id){ asks.erase(asks.begin() + i); return true; }
        for(int i = 0; i < (int)bids.size(); i++)
            if(bids[i].id == id){ bids.erase(bids.begin() + i); return true; }
        return false;
    }
};


struct Op { int type, id, price, qty; };   // 0 = buy, 1 = sell, 2 = cancel
vector<Op> generate(int n, unsigned seed = 42){
    mt19937 rng(seed);
    vector<Op> ops; ops.reserve(n);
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


template <typename Book>
long long run(Book& b, const vector<Op>& ops, vector<long long>& lat){
    long long cancelsOk = 0;
    lat.clear(); lat.reserve(ops.size());
    for(const auto& op : ops){
        auto t0 = chrono::steady_clock::now();
        if(op.type == 0) b.matchBuy(op.id, op.price, op.qty);
        else if(op.type == 1) b.matchSell(op.id, op.price, op.qty);
        else if(b.cancel(op.id)) cancelsOk++;
        auto t1 = chrono::steady_clock::now();
        lat.push_back(chrono::duration_cast<chrono::nanoseconds>(t1 - t0).count());
    }
    return cancelsOk;
}


long long pct(vector<long long> v, double p){
    sort(v.begin(), v.end());
    size_t idx = (size_t)ceil(p / 100.0 * v.size());
    if(idx > 0) idx--;
    return v[idx];
}

template <typename Book>
void bench(const char* name, const vector<Op>& ops){
    Book b;
    b.verbose = false;
    vector<long long> lat;
    auto t0 = chrono::steady_clock::now();
    long long c = run(b, ops, lat);
    auto t1 = chrono::steady_clock::now();
    double ms = chrono::duration<double, milli>(t1 - t0).count();
    cout << name << ": total " << ms << " ms | trades=" << b.trades
         << " volume=" << b.volume << " cancels_ok=" << c
         << " | p50=" << pct(lat, 50) << "ns p99=" << pct(lat, 99)
         << "ns p99.9=" << pct(lat, 99.9) << "ns\n";
}
void testSpsc(){
    SpscQueue<int> q(1024);
    const int N = 1000000;
    thread p([&]{ for(int i = 0; i < N; i++) while(!q.push(i)) {} });
    long long bad = 0; int x;
    for(int i = 0; i < N; ){
        if(q.pop(x)){ if(x != i) bad++; i++; }
    }
    p.join();
    cout << "SPSC test: " << (bad == 0 ? "PASS" : "FAIL")
         << " (out of order: " << bad << ")\n";
}

void pipeline(const vector<Op>& ops){
    SpscQueue<Op> q(1 << 16);
    OrderBook b;
    b.verbose = false;
    long long cancelsOk = 0;
    auto t0 = chrono::steady_clock::now();
    thread producer([&]{
        for(const auto& op : ops)
            while(!q.push(op)) {}
    });
    size_t done = 0;
    Op op;
    while(done < ops.size()){
        if(!q.pop(op)) continue;
        if(op.type == 0) b.matchBuy(op.id, op.price, op.qty);
        else if(op.type == 1) b.matchSell(op.id, op.price, op.qty);
        else if(b.cancel(op.id)) cancelsOk++;
        done++;
    }
    producer.join();
    auto t1 = chrono::steady_clock::now();
    double ms = chrono::duration<double, milli>(t1 - t0).count();
    cout << "Pipeline (SPSC): total " << ms << " ms | trades=" << b.trades
         << " volume=" << b.volume << " cancels_ok=" << cancelsOk << "\n";
}
int main(int argc, char** argv){
    int n = argc > 1 ? atoi(argv[1]) : 20000;
    auto ops = generate(n);
    cout << "orders: " << n << "\n";
    bench<OrderBook>("OrderBook", ops);
    bench<NaiveBook>("NaiveBook", ops);
    testSpsc();
    pipeline(ops);
}