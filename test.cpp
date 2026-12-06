#include <iostream>
#include <map>
int main() {
    std::map<int, int> asks;   // price -> quantity
    asks[12] = 50;
    asks[10] = 70;
    asks[11] = 30;
    std::cout << "Best ask: " << asks.begin()->first
              << " x " << asks.begin()->second << "\n";
}
