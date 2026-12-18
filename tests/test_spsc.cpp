#include "../spsc_queue.h"
#include <thread>
#include <iostream>

static int fails = 0;
#define CHECK(c) do { if(!(c)) { std::cout << "FAIL line " << __LINE__ << ": " #c "\n"; fails++; } } while(0)

int main(){
    {   // empty and full behaviour
        SpscQueue<int> q(4);
        int x;
        CHECK(!q.pop(x));
        for(int i = 0; i < 4; i++) CHECK(q.push(i));
        CHECK(!q.push(99));
        for(int i = 0; i < 4; i++){ CHECK(q.pop(x)); CHECK(x == i); }
        CHECK(!q.pop(x));
    }
    {   // wraparound: many push/pop cycles on a tiny queue
        SpscQueue<int> q(4);
        int x;
        bool ok = true;
        for(int i = 0; i < 1000; i++) ok = ok && q.push(i) && q.pop(x) && x == i;
        CHECK(ok);
    }
    {   // two threads, in-order delivery
        SpscQueue<int> q(1024);
        const int N = 1000000;
        std::thread p([&]{ for(int i = 0; i < N; i++) while(!q.push(i)) {} });
        long long bad = 0;
        int x;
        for(int i = 0; i < N; ){ if(q.pop(x)){ if(x != i) bad++; i++; } }
        p.join();
        CHECK(bad == 0);
    }
    std::cout << (fails == 0 ? "PASS" : "FAIL") << "\n";
    return fails == 0 ? 0 : 1;
}