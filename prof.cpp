#define BENCH
#include "book.cpp"
#include <vector>
#include <random>
#include <cstdlib>

struct Op { int type, id, price, qty; };

int main(int argc, char** argv){
    int n = argc > 1 ? atoi(argv[1]) : 20000;
    mt19937 rng(42);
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
    OrderBook b; b.verbose = false;
    for(const auto& op : ops){
        if(op.type == 0) b.matchBuy(op.id, op.price, op.qty);
        else if(op.type == 1) b.matchSell(op.id, op.price, op.qty);
        else b.cancel(op.id);
    }
    cout << "trades=" << b.trades << " volume=" << b.volume << "\n";
}