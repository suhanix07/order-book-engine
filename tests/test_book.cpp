#define BENCH
#include "../book.cpp"
#include <random>

static int fails = 0;
#define CHECK(c) do { if(!(c)) { cout << "FAIL line " << __LINE__ << ": " #c "\n"; fails++; } } while(0)

static void load(OrderBook& b){
    b.verbose = false;
    b.addAsk(1, 12, 50);
    b.addAsk(2, 10, 30);
    b.addAsk(3, 11, 20);
    b.addAsk(4, 10, 40);
    b.addAsk(5, 13, 60);
    b.addAsk(6, 11, 10);
}

// number of orders at a price level, or -1 if the level does not exist
static int levelSize(const OrderBook& b, int price, bool bid){
    if(bid){
        auto it = b.bids.find(price);
        return it == b.bids.end() ? -1 : (int)it->second.size();
    }
    auto it = b.asks.find(price);
    return it == b.asks.end() ? -1 : (int)it->second.size();
}

static bool consistent(const OrderBook& b){
    size_t count = 0;
    for(const auto& lv : b.asks){
        if(lv.second.empty()) return false;
        for(const auto& o : lv.second){
            count++;
            auto f = b.idx.find(o.id);
            if(f == b.idx.end() || f->second.isBid || f->second.price != lv.first) return false;
            if(&*f->second.it != &o) return false;
            if(o.qty <= 0 || o.price != lv.first) return false;
        }
    }
    for(const auto& lv : b.bids){
        if(lv.second.empty()) return false;
        for(const auto& o : lv.second){
            count++;
            auto f = b.idx.find(o.id);
            if(f == b.idx.end() || !f->second.isBid || f->second.price != lv.first) return false;
            if(&*f->second.it != &o) return false;
            if(o.qty <= 0 || o.price != lv.first) return false;
        }
    }
    if(count != b.idx.size()) return false;
    if(!b.asks.empty() && !b.bids.empty() && b.bids.begin()->first >= b.asks.begin()->first) return false;
    return true;
}

static void testSweep(){
    OrderBook b; load(b);
    b.matchBuy(7, 20, 200);
    CHECK(b.trades == 6);
    CHECK(b.volume == 200);
    CHECK(b.asks.size() == 1);
    CHECK(b.asks.begin()->first == 13);
    CHECK(b.asks.begin()->second.front().id == 5);
    CHECK(b.asks.begin()->second.front().qty == 10);
    CHECK(b.bids.empty());
}

static void testPartialFill(){
    OrderBook b; load(b);
    b.matchBuy(7, 10, 25);
    CHECK(b.trades == 1);
    CHECK(b.volume == 25);
    CHECK(levelSize(b, 10, false) == 2);
    CHECK(b.asks[10].front().qty == 5);
}

static void testNoMatchRests(){
    OrderBook b; load(b);
    b.matchBuy(7, 9, 50);
    CHECK(b.trades == 0);
    CHECK(levelSize(b, 9, true) == 1);
    CHECK(b.bids[9].front().id == 7);
    CHECK(b.bids[9].front().qty == 50);
}

static void testExactFill(){
    OrderBook b; b.verbose = false;
    b.matchBuy(1, 10, 10);
    b.matchSell(2, 10, 10);
    CHECK(b.trades == 1);
    CHECK(b.volume == 10);
    CHECK(b.bids.empty());
    CHECK(b.asks.empty());
    CHECK(b.idx.empty());
}

static void testTimePriority(){
    OrderBook b; load(b);
    b.matchBuy(7, 10, 30);                 // exactly order 2, which arrived first at price 10
    CHECK(levelSize(b, 10, false) == 1);
    CHECK(b.asks[10].front().id == 4);
}

static void testCancel(){
    OrderBook b; load(b);
    CHECK(b.cancel(4));
    CHECK(levelSize(b, 10, false) == 1);
    CHECK(b.cancel(2));
    CHECK(levelSize(b, 10, false) == -1);   // empty level is removed
    CHECK(!b.cancel(2));                    // already cancelled
    CHECK(!b.cancel(99));                   // never existed
}

static void testCancelRestingBid(){
    OrderBook b; load(b);
    b.matchBuy(7, 9, 50);
    CHECK(b.cancel(7));
    CHECK(b.bids.empty());
}

static void testCancelRestingAsk(){
    OrderBook b; b.verbose = false;
    b.matchSell(1, 12, 10);                 // rests as an ask
    CHECK(b.cancel(1));
    CHECK(b.asks.empty());
    CHECK(b.bids.empty());
    CHECK(b.idx.empty());
}

static void testCancelFilledFails(){
    OrderBook b; load(b);
    b.matchBuy(8, 10, 30);                  // fully fills order 2
    CHECK(!b.cancel(2));
    CHECK(b.cancel(4));
}

static void testPartialKeepsIndexValid(){
    OrderBook b; load(b);
    b.matchBuy(8, 10, 20);                  // partly fills order 2, which keeps 10
    CHECK(b.cancel(2));
    CHECK(levelSize(b, 10, false) == 1);
    CHECK(b.asks[10].front().id == 4);
}

static void testRandomInvariants(){
    OrderBook b; b.verbose = false;
    mt19937 rng(1);
    int nextId = 1;
    bool ok = true;
    for(int i = 0; i < 20000 && ok; i++){
        if(rng() % 100 < 30 && nextId > 1) b.cancel((int)(rng() % (nextId - 1)) + 1);
        else if(rng() % 2) b.matchBuy(nextId++, 950 + (int)(rng() % 56), 1 + (int)(rng() % 100));
        else b.matchSell(nextId++, 995 + (int)(rng() % 56), 1 + (int)(rng() % 100));
        if(i % 100 == 0) ok = consistent(b);
    }
    CHECK(ok);
    CHECK(consistent(b));
}

int main(){
    testSweep();
    testPartialFill();
    testNoMatchRests();
    testExactFill();
    testTimePriority();
    testCancel();
    testCancelRestingBid();
    testCancelRestingAsk();
    testCancelFilledFails();
    testPartialKeepsIndexValid();
    testRandomInvariants();
    cout << (fails == 0 ? "PASS" : "FAIL") << " (" << fails << " failed checks)\n";
    return fails == 0 ? 0 : 1;
}