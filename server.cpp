#define BENCH
#include "book.cpp"
#include "spsc_queue.h"
#include "wal.h"
#include <thread>
#include <atomic>
#include <string>
#include <cstring>
#include <cstdlib>
#include <csignal>
#include <sys/socket.h>
#include <netinet/in.h>

struct Msg { int type, id, price, qty; };   // 0 buy, 1 sell, 2 cancel

static void applyMsg(OrderBook& b, const Msg& m) {
    if (m.type == 0) b.matchBuy(m.id, m.price, m.qty);
    else if (m.type == 1) b.matchSell(m.id, m.price, m.qty);
    else b.cancel(m.id);
}

int main(int argc, char** argv) {
    int port = argc > 1 ? atoi(argv[1]) : 9000;
    string walPath = argc > 2 ? argv[2] : "server.wal";

    OrderBook book;
    book.verbose = false;
    long long recovered = walReplay(walPath, [&](const WalRecord& r) {
        applyMsg(book, {r.type, r.id, r.price, r.qty});
    });
    cout << "recovered " << recovered << " orders from " << walPath << "\n";

    Wal wal(walPath, 1000);
    SpscQueue<Msg> q(1 << 16);
    atomic<long long> synced{recovered};

    // Engine thread: log first, then apply. When idle, flush the log and publish how far it is durable.
    thread engine([&] {
        long long cnt = recovered, lastSynced = recovered;
        Msg m;
        while (true) {
            if (!q.pop(m)) {
                if (cnt != lastSynced) {
                    wal.sync();
                    lastSynced = cnt;
                    synced.store(cnt, memory_order_release);
                }
                this_thread::yield();
                continue;
            }
            wal.append(m.type, m.id, m.price, m.qty);
            applyMsg(book, m);
            cnt++;
        }
    });
    engine.detach();

    signal(SIGPIPE, SIG_IGN);
    int ls = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    if (bind(ls, (sockaddr*)&addr, sizeof addr) < 0 || listen(ls, 8) < 0) {
        perror("bind/listen");
        return 1;
    }
    cout << "listening on 127.0.0.1:" << port << endl;

    long long enqueued = recovered;
    while (true) {
        int c = accept(ls, nullptr, nullptr);
        if (c < 0) continue;
        string buf;
        char tmp[65536];
        bool open = true;
        while (open) {
            ssize_t n = recv(c, tmp, sizeof tmp, 0);
            if (n <= 0) break;
            buf.append(tmp, n);
            size_t pos;
            while ((pos = buf.find('\n')) != string::npos) {
                string line = buf.substr(0, pos);
                buf.erase(0, pos + 1);
                char cmd[16];
                int id, price, qty;
                Msg m{};
                bool isOrder = false;
                if (sscanf(line.c_str(), "%15s %d %d %d", cmd, &id, &price, &qty) == 4) {
                    if (!strcmp(cmd, "BUY")) { m = {0, id, price, qty}; isOrder = true; }
                    else if (!strcmp(cmd, "SELL")) { m = {1, id, price, qty}; isOrder = true; }
                } else if (sscanf(line.c_str(), "%15s %d", cmd, &id) == 2 && !strcmp(cmd, "CANCEL")) {
                    m = {2, id, 0, 0};
                    isOrder = true;
                }
                if (isOrder) {
                    while (!q.push(m)) {}
                    enqueued++;
                } else if (line == "STATS") {
                    // Wait until every accepted order is applied and flushed to the log.
                    while (synced.load(memory_order_acquire) != enqueued) this_thread::yield();
                    char out[160];
                    snprintf(out, sizeof out, "STATS orders=%lld trades=%lld volume=%lld\n",
                             enqueued, book.trades, book.volume);
                    send(c, out, strlen(out), 0);
                } else if (line == "QUIT") {
                    open = false;
                    break;
                }
            }
        }
        close(c);
    }
}