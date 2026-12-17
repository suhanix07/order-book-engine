#include <iostream>
#include <string>
#include <random>
#include <chrono>
#include <cstdlib>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
using namespace std;

int main(int argc, char** argv) {
    int port = argc > 1 ? atoi(argv[1]) : 9000;
    int n = argc > 2 ? atoi(argv[2]) : 100000;
    int base = argc > 3 ? atoi(argv[3]) : 0;     // first order id is base + 1

    int s = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (connect(s, (sockaddr*)&a, sizeof a) < 0) { perror("connect"); return 1; }

    mt19937 rng(42);
    int nextId = base + 1;
    string batch;
    auto flush = [&] {
        size_t off = 0;
        while (off < batch.size()) {
            ssize_t w = send(s, batch.data() + off, batch.size() - off, 0);
            if (w <= 0) { perror("send"); exit(1); }
            off += w;
        }
        batch.clear();
    };

    auto t0 = chrono::steady_clock::now();
    for (int i = 0; i < n; i++) {
        int sent = nextId - 1 - base;
        if (rng() % 100 < 30 && sent > 0) {
            int id = base + 1 + (int)(rng() % sent);
            batch += "CANCEL " + to_string(id) + "\n";
        } else if (rng() % 2) {
            int price = 950 + (int)(rng() % 56);
            int qty = 1 + (int)(rng() % 100);
            batch += "BUY " + to_string(nextId++) + " " + to_string(price) + " " + to_string(qty) + "\n";
        } else {
            int price = 995 + (int)(rng() % 56);
            int qty = 1 + (int)(rng() % 100);
            batch += "SELL " + to_string(nextId++) + " " + to_string(price) + " " + to_string(qty) + "\n";
        }
        if (batch.size() > 60000) flush();
    }
    flush();

    string req = "STATS\n";
    send(s, req.data(), req.size(), 0);
    string resp;
    char ch;
    while (recv(s, &ch, 1, 0) == 1 && ch != '\n') resp += ch;
    auto t1 = chrono::steady_clock::now();
    double sec = chrono::duration<double>(t1 - t0).count();

    cout << resp << "\n";
    if (n > 0)
        cout << n << " orders in " << sec * 1000 << " ms = " << (long long)(n / sec)
             << " orders/s end-to-end (network + log + matching)\n";
    close(s);
}