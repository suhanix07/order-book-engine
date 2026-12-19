#include <list>
#include <map>
#include <iostream>
#include <unordered_map>
using namespace std;

struct Order{
    int id, price, qty;
};

struct Loc{
    bool isBid;
    int price;
    list<Order>::iterator it;
};

template <typename Book>
void printSide(const Book& b){
    for(const auto& a : b){
        cout << a.first << ": ";
        for(const auto& o : a.second) cout << o.id << "(" << o.qty << ") ";
        cout << "\n";
    }
}

class OrderBook {
public:
OrderBook() { idx.reserve(1 << 17); }
bool verbose = true;
long long trades = 0;
long long volume = 0;
unordered_map<int, Loc> idx;
map<int, list<Order>> asks;
map<int, list<Order>, greater<int>> bids;

bool cancel(int id){
    if(idx.find(id) == idx.end()){
        if(verbose)cout << "CANCEL FAILED " << id << "\n";
        return false;
    }
    else{
        Loc loc = idx[id];
        if(loc.isBid){
            auto level = bids.find(loc.price);
            level->second.erase(loc.it);
            if(level->second.empty()) bids.erase(level);
        }
        else{
            auto level = asks.find(loc.price);
            level->second.erase(loc.it);
            if(level->second.empty()) asks.erase(level);
        }
        idx.erase(id);
        if(verbose) cout << "CANCELLED " << id << "\n";
        return true;
    }
}

void addAsk(int id, int price, int qty){
    Order o = {id, price, qty};
    asks[price].push_back(o);
    Loc l = {false, price, prev(asks[price].end())};
    idx[id] = l;
}

void matchBuy(int id, int price, int qty){
    while(qty && !asks.empty()){
        auto it = asks.begin();
        if(it->first > price) break;
        else{
            if(it->second.front().qty <= qty){
                int tq = it->second.front().qty;
                if(verbose) cout << "TRADE " << tq << "@" << it->second.front().price << "\n";
                trades++; volume += tq;
                qty -= tq;
                idx.erase(it->second.front().id);
                it->second.pop_front();
                if(it->second.empty()){
                    asks.erase(it);
                }
            }
            else{
                int tq = qty;
                int diff = it->second.front().qty - tq;
                if(verbose) cout << "TRADE " << tq << "@" << it->second.front().price << "\n";
                trades++; volume += tq;
                qty = 0;
                it->second.front().qty = diff;
            }
        }
    }
    if(qty){
        Order o = {id, price, qty};
        auto& lvl = bids[price];
        lvl.push_back(o);
        idx[id] = {true, price, prev(lvl.end())};
    }
}

void matchSell(int id, int price, int qty){
    while(qty && !bids.empty()){
        auto it = bids.begin();
        if(it->first < price) break;
        else{
            if(it->second.front().qty <= qty){
                int tq = it->second.front().qty;
                if(verbose) cout << "TRADE " << tq << "@" << it->second.front().price << "\n";
                trades++; volume += tq;
                qty -= tq;
                idx.erase(it->second.front().id);
                it->second.pop_front();
                if(it->second.empty()){
                    bids.erase(it);
                }
            }
            else{
                int tq = qty;
                int diff = it->second.front().qty - tq;
                if(verbose) cout << "TRADE " << tq << "@" << it->second.front().price << "\n";
                trades++; volume += tq;
                qty = 0;
                it->second.front().qty = diff;
            }
        }
    }
    if(qty){
        Order o = {id, price, qty};
        auto& lvl = asks[price];
        lvl.push_back(o);
        idx[id] = {false, price, prev(lvl.end())};
    }
}


void printBoth(){
    cout << "ASKS:\n"; printSide(asks);
    cout << "BIDS:\n"; printSide(bids);
}

};


void loadBook(OrderBook& ob){
    ob.addAsk(1, 12, 50);
    ob.addAsk(2, 10, 30);
    ob.addAsk(3, 11, 20);
    ob.addAsk(4, 10, 40);
    ob.addAsk(5, 13, 60);
    ob.addAsk(6, 11, 10);
}
#ifndef BENCH
int main(){
    OrderBook ob;
    loadBook(ob);
    cout << "--- G1: cancel 4 ---\n"; ob.cancel(4); ob.printBoth();
    cout << "--- G2: cancel 2 ---\n"; ob.cancel(2); ob.printBoth();
    cout << "--- G3: cancel 2 again ---\n"; ob.cancel(2);
    cout << "--- G4: cancel unknown id 99 ---\n"; ob.cancel(99);
    cout << "--- G5: buy 50 @ 9 rests, then cancel it ---\n";
    ob.matchBuy(7, 9, 50); ob.printBoth(); ob.cancel(7); ob.printBoth();
    cout << "--- G6: buy 30 @ 11 fills 3 and 6, then cancel 3 ---\n";
    ob.matchBuy(8, 11, 30); ob.cancel(3); ob.printBoth();
    cout << "--- G7: buy 20 @ 12 partly fills 1, then cancel 1 ---\n";
    ob.matchBuy(9, 12, 20); ob.printBoth(); ob.cancel(1); ob.printBoth();
    OrderBook ob2;
    loadBook(ob2);
    ob2.verbose = false;
    ob2.matchBuy(7, 20, 200);
    cout << "--- H ---\ntrades=" << ob2.trades << " volume=" << ob2.volume << "\n";
    cout << "--- I: sell rests, then cancel ---\n";
    OrderBook ob3;
    ob3.matchSell(1, 12, 10); ob3.printBoth();
    ob3.cancel(1); ob3.printBoth();
}
#endif