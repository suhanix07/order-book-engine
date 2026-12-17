#pragma once
#include <cstdio>
#include <cstdint>
#include <string>
#include <unistd.h>

struct WalRecord {
    int32_t type, id, price, qty;   // type: 0 buy, 1 sell, 2 cancel
    uint32_t crc;
};

inline uint32_t walCrc(const WalRecord& r) {
    uint32_t h = 2166136261u;       // FNV-1a over the four fields
    const int32_t f[4] = {r.type, r.id, r.price, r.qty};
    for (int32_t v : f)
        for (int i = 0; i < 4; i++) {
            h ^= (uint32_t)((v >> (8 * i)) & 0xFF);
            h *= 16777619u;
        }
    return h;
}

class Wal {
public:
    Wal(const std::string& path, size_t syncEvery = 1) : syncEvery_(syncEvery) {
        f_ = std::fopen(path.c_str(), "ab");
    }
    ~Wal() { if (f_) { std::fflush(f_); std::fclose(f_); } }

    void append(int type, int id, int price, int qty) {
        WalRecord r{type, id, price, qty, 0};
        r.crc = walCrc(r);
        std::fwrite(&r, sizeof r, 1, f_);
        if (++pending_ >= syncEvery_) sync();
    }
    void sync() {
        std::fflush(f_);
        fsync(fileno(f_));
        pending_ = 0;
    }
private:
    std::FILE* f_ = nullptr;
    size_t syncEvery_, pending_ = 0;
};

// Replays valid records in order. Stops at end of file, a torn (short) record, or a bad checksum.
template <typename Fn>
size_t walReplay(const std::string& path, Fn fn) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return 0;
    size_t n = 0;
    WalRecord r;
    while (std::fread(&r, sizeof r, 1, f) == 1) {
        if (r.crc != walCrc(r)) break;
        fn(r);
        n++;
    }
    std::fclose(f);
    return n;
}