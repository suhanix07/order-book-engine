#include <list>
#include <map>
#include <iostream>
using namespace std;

struct Order{
    int id, price, qty;
};

map<int, list<Order>> asks;
map<int, list<Order>, greater<int>> bids;

void addAsk(int id, int price, int qty){
    Order o = {id, price, qty};
    asks[price].push_back(o);
}

void printBook(map<int, list<Order>>& asks){
    for(auto& a : asks){
        cout << a.first << ": " ;
        for(auto& kk : a.second){
            cout << kk.id << "(" << kk.qty << ")" << " ";
        }
        cout << "\n";
    }
}

void matchBuy(int id, int price, int qty){
    while(qty && !asks.empty()){
        auto it = asks.begin();
        if(it->first > price) break;
        else{
            if(it->second.front().qty <= qty){
                cout << "TRADE " << it->second.front().qty << "@" << it->second.front().price << "\n";
                qty -= it->second.front().qty;
                it->second.pop_front();
                if(it->second.empty()){
                    asks.erase(it);
                }
            }
            else{
                int diff = it->second.front().qty - qty;
                cout << "TRADE " << qty << "@" << it->second.front().price << "\n";
                qty = 0;
                it->second.front().qty = diff;
            }
        }
    }
    if(qty){
        Order o = {id, price, qty};
        bids[price].push_back(o);
    }
}

void matchSell(int id, int price, int qty){
    while(qty && !bids.empty()){
        auto it = bids.begin();
        if(it->first < price) break;
        else{
            if(it->second.front().qty <= qty){
                cout << "TRADE " << it->second.front().qty << "@" << it->second.front().price << "\n";
                qty -= it->second.front().qty;
                it->second.pop_front();
                if(it->second.empty()){
                    bids.erase(it);
                }
            }
            else{
                int diff = it->second.front().qty - qty;
                cout << "TRADE " << qty << "@" << it->second.front().price << "\n";
                qty = 0;
                it->second.front().qty = diff;
            }
        }
    }
    if(qty){
        Order o = {id, price, qty};
        asks[price].push_back(o);
    }
}

template <typename Book>
void printSide(const Book& b){
    for(const auto& a : b){
        cout << a.first << ": ";
        for(const auto& o : a.second) cout << o.id << "(" << o.qty << ") ";
        cout << "\n";
    }
}

void printBoth(){
    cout << "ASKS:\n"; printSide(asks);
    cout << "BIDS:\n"; printSide(bids);
}

void loadBook(){
    asks.clear();
    addAsk(1, 12, 50);
    addAsk(2, 10, 30);
    addAsk(3, 11, 20);
    addAsk(4, 10, 40);
    addAsk(5, 13, 60);
    addAsk(6, 11, 10);
}

int main(){
    loadBook();
    cout << "--- A: buy 50 @ 9 ---\n";    matchBuy(7, 9, 50);     printBoth();
    cout << "--- B: sell 20 @ 8 ---\n";   matchSell(8, 8, 20);    printBoth();
    cout << "--- C: sell 50 @ 9 ---\n";   matchSell(9, 9, 50);    printBoth();
    cout << "--- D: buy 100 @ 10 ---\n";  matchBuy(10, 10, 100);  printBoth();
    cout << "--- E: sell 10 @ 10 ---\n";  matchSell(11, 10, 10);  printBoth();
    cout << "--- F: reload, buy 30 @ 10 ---\n";
    loadBook(); bids.clear(); matchBuy(12, 10, 30); printBoth();
}