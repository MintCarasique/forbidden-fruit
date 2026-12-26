// The compressed files of iOS: galaxys_unpack.h with threads, files that change, errors of the card, and inflate_fast of the kernel
// (inffast.c) with what the zlib of this computer has packed. Usage: unpack-test
#include <cerrno>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <random>
#include <thread>
#include <vector>
#include <atomic>
#include <zlib.h>

// The unpacking half of the kernel's zlib, under names of its own; see unpack-test.sh.
extern "C" int kz_block(const unsigned char *src, unsigned n, unsigned char *to, unsigned room, unsigned *got, unsigned in_step, unsigned out_step);

static std::mutex lock_;
static std::condition_variable_any wake_;
static std::atomic<long> held{0};
static void *get(size_t n) { ++held; return malloc(n); }
static void put(void *p) { --held; free(p); }
struct Engine { int alive; };
static int inflate_one(Engine *z, const uint8_t *src, uint32_t n, uint8_t *to, uint32_t room, uint32_t *got) {
  z->alive = 1; *got = 0;
  if ((src[0] & 15) == 15) { uint32_t m = n - 1 < room ? n - 1 : room; memcpy(to, src + 1, m); *got = m; return 0; }
  unsigned g = 0;
  // exactly as much memory as the data has: one byte too far is a finding of the sanitizer
  std::vector<uint8_t> in(src, src + n), out(room);
  int r = kz_block(in.data(), n, out.data(), room, &g, 0, 0);
  memcpy(to, out.data(), g); *got = g;
  return r ? EIO : 0;
}
#define GZ_STREAM Engine
#define GZ_ALLOC(n) get(n)
#define GZ_FREE(p) put(p)
#define GZ_LOCK() lock_.lock()
#define GZ_UNLOCK() lock_.unlock()
#define GZ_WAIT(p) wake_.wait(lock_)
#define GZ_WAKE(p) wake_.notify_all()
#define GZ_INFLATE(z, src, n, dst, room, got) inflate_one(z, src, n, dst, room, got)
#define GZ_INFLATE_END(z) ((void)(z))
#include "galaxys_unpack.h"

static int failed;
#define CHECK(c, ...) do { if (!(c)) { ++failed; printf("FAILED line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct File { std::vector<uint8_t> plain, fork; std::atomic<int> bad{0}; std::atomic<int> reads{0}; };
static int read_fork(void *with, uint64_t at, void *to, uint32_t n) {
  File *f = (File *)with; ++f->reads;
  if (f->bad.load()) return EIO;
  if (at + n > f->fork.size()) return EIO;
  memcpy(to, f->fork.data() + at, n); return 0;
}
static void be(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void le(uint8_t *p, uint32_t v) { p[3] = v >> 24; p[2] = v >> 16; p[1] = v >> 8; p[0] = v; }

static std::vector<uint8_t> make(std::mt19937 &g, size_t n, int kind) {
  std::vector<uint8_t> d(n);
  for (size_t i = 0; i < n; i++) switch (kind) {
    case 0: d[i] = g(); break;                                   // nothing to pack
    case 1: d[i] = "the quick brown fox "[(i + (g() % 97 == 0)) % 20]; break;
    case 2: d[i] = 0; break;                                     // distance 1, length 258
    case 3: d[i] = i > 40 && g() % 16 ? d[i - 1 - g() % (i < 32000 ? i - 1 : 32000) % 7] : g() % 64; break;
    default: d[i] = i > 9000 && g() % 40 ? d[i - 9000] : g() % 200; break;
  }
  return d;
}
static void pack(File &f, uint32_t data, bool whole) {
  const uint32_t blocks = (f.plain.size() + GZ_BLOCK - 1) / GZ_BLOCK;
  std::vector<uint8_t> body, table(8 + blocks * 8);
  le(table.data() + 4, blocks);
  for (uint32_t b = 0; b < blocks; b++) {
    const size_t n = std::min<size_t>(GZ_BLOCK, f.plain.size() - (size_t)b * GZ_BLOCK);
    std::vector<uint8_t> out(compressBound(n) + 1); uLongf m = out.size();
    compress2(out.data(), &m, f.plain.data() + (size_t)b * GZ_BLOCK, n, 1 + b % 9);
    if (m > n) { out.resize(n + 1); out[0] = 0xff; memcpy(&out[1], f.plain.data() + (size_t)b * GZ_BLOCK, n); m = n + 1; }
    le(&table[8 + b * 8], 4 + blocks * 8 + body.size()); le(&table[12 + b * 8], m);
    body.insert(body.end(), out.begin(), out.begin() + m);
  }
  f.fork.assign(data, 0); be(&f.fork[0], data);
  f.fork.insert(f.fork.end(), table.begin(), table.end());
  f.fork.insert(f.fork.end(), body.begin(), body.end());
  if (whole) f.fork.resize(f.fork.size() + 50);
}

int main() {
  std::mt19937 g(4711);
  // ---- the unpacking itself, against the zlib of this computer; also in small steps, so that every way in and out of the fast part is used
  for (int i = 0; i < 1500; i++) {
    const size_t n = i % 5 == 0 ? g() % 400 + 1 : g() % 65536 + 1;
    auto d = make(g, n, i % 5);
    const int strategy = i % 7 == 0 ? Z_FIXED : i % 7 == 1 ? Z_HUFFMAN_ONLY : Z_DEFAULT_STRATEGY;
    z_stream z{}; deflateInit2(&z, 1 + g() % 9, Z_DEFLATED, 9 + g() % 7, 8, strategy);
    std::vector<uint8_t> p(deflateBound(&z, n) + 64), out(n);
    z.next_in = d.data(); z.avail_in = n; z.next_out = p.data(); z.avail_out = p.size(); deflate(&z, Z_FINISH);
    p.resize(z.total_out); p.shrink_to_fit(); deflateEnd(&z);
    unsigned got = 0;
    int r = kz_block(p.data(), p.size(), out.data(), n, &got, i % 3 ? 0 : 1 + g() % 700, i % 4 ? 0 : 1 + g() % 2000);
    CHECK(!r && got == n && !memcmp(out.data(), d.data(), n), "stream %d: %d, %u of %zu", i, r, got, n);
    if (p.size() > 20) {                                          // broken data: an error or other bytes, but nothing outside of the memory
      for (int k = 0; k < 4; k++) { auto q = p; for (int m = 0; m < 1 + k; m++) q[g() % q.size()] ^= 1 << g() % 8; kz_block(q.data(), q.size(), out.data(), n, &got, 0, 0); }
      auto q = p; q.resize(g() % p.size()); q.shrink_to_fit(); kz_block(q.data(), q.size(), out.data(), n, &got, 0, 0);
    }
  }
  // ---- files: every way to ask
  std::vector<File> files(30);
  for (size_t i = 0; i < files.size(); i++) {
    files[i].plain = make(g, i == 0 ? 1 : i == 1 ? GZ_BLOCK : i == 2 ? 3 * GZ_BLOCK : i == 3 ? 5000 : 1 + g() % (9 * GZ_BLOCK), i % 5);
    pack(files[i], i % 4 == 3 ? 16 : 256, i % 3);
  }
  auto ask = [&](size_t i, uint64_t from, uint64_t n, std::mt19937 &r, bool keep, uint32_t id) {
    File &f = files[i];
    gz_file_t q{&f, id, keep, f.plain.size(), read_fork, &f};
    std::vector<std::vector<uint8_t>> mem; std::vector<gz_part_t> part; uint64_t have = 0;
    while (have < n) { uint64_t m = r() % 3 ? n - have : 1 + r() % (n - have); mem.emplace_back(m); have += m; }
    for (auto &m : mem) part.push_back({m.data(), m.size()});
    uint64_t done = 0; int err = gz_fetch(&q, from, n, part.data(), part.size(), &done);
    if (f.bad.load()) return;
    bool good = !err && done == n; size_t at = from;
    for (auto &m : mem) { good = good && !memcmp(m.data(), f.plain.data() + at, m.size()); at += m.size(); }
    CHECK(good, "file %zu from %llu n %llu: %d, %llu there", i, (unsigned long long)from, (unsigned long long)n, err, (unsigned long long)done);
  };
  for (size_t i = 0; i < files.size(); i++) ask(i, 0, files[i].plain.size(), g, i & 1, 1);
  { // one file page by page: each block is unpacked once, the table is read once
    File &f = files[2]; f.reads = 0; const uint32_t before = gz.unpacked;
    for (uint64_t at = 0; at < f.plain.size(); at += 4096) ask(2, at, 4096, g, true, 77);
    CHECK(gz.unpacked - before == 3, "%u blocks unpacked for 3", gz.unpacked - before);
    CHECK(f.reads <= 5, "%d readings", f.reads.load());
  }
  { // the same vnode with another number is another file
    File &f = files[5]; ask(5, 0, 4096 < f.plain.size() ? 4096 : f.plain.size(), g, true, 1);
    f.plain = make(g, f.plain.size(), 1); pack(f, 256, true); ask(5, 0, f.plain.size() / 2 + 1, g, true, 2);
  }
  // a card that does not answer: an error, and afterwards everything is right again
  for (int i = 0; i < 40; i++) { files[7].bad = 1; ask(7, 0, files[7].plain.size(), g, true, 100 + i); files[7].bad = 0; ask(7, 0, files[7].plain.size(), g, true, 100 + i); }
  { // a packed block that is broken
    File &f = files[2]; auto good = f.fork; for (size_t k = 300; k < f.fork.size(); k += 50) f.fork[k] ^= 0x55;
    std::vector<uint8_t> to(4096); gz_part_t part{to.data(), to.size()}; uint64_t done; gz_file_t q{&f, 500, 1, f.plain.size(), read_fork, &f};
    CHECK(gz_fetch(&q, 70000, 4096, &part, 1, &done) != 0, "a broken block is taken"); f.fork = good; ask(2, 70000, 4096, g, true, 500);
  }
  std::vector<std::thread> all;
  for (int t = 0; t < 8; t++) all.emplace_back([&, t] {
    std::mt19937 r(t);
    for (int k = 0; k < 1200; k++) {
      size_t i = r() % 100 < 70 ? 8 + r() % 4 : r() % files.size(); if (i == 7) continue;
      const uint64_t size = files[i].plain.size(), from = r() % size; uint64_t n = 1 + r() % (r() % 4 ? 32768 : 200000);
      ask(i, r() % 2 ? from : from / GZ_BLOCK * GZ_BLOCK, std::min(n, size - from), r, r() % 10 != 0, i == 5 ? 2 : i == 2 ? 500 : 1);
    }
  });
  for (auto &t : all) t.join();
  for (auto &s : gz.slot) CHECK(!s.busy && !s.users, "a slot is still in use");
  for (auto &e : gz.engine) CHECK(!e.busy, "an engine is still in use");
  long mine = 0; for (auto &s : gz.slot) mine += !!s.data; for (auto &t : gz.table) mine += !!t.entry; for (auto &e : gz.engine) mine += !!e.packed;
  CHECK(held == mine, "%ld pieces of memory, %ld known", held.load(), mine);
  for (auto &s : gz.slot) if (s.data) put(s.data);
  for (auto &t : gz.table) if (t.entry) put(t.entry);
  for (auto &e : gz.engine) if (e.packed) put(e.packed);
  printf("unpack-test: %s; asked %u, there already %u, straight %u, unpacked %u, tables %u, waited %u\n", failed ? "FAILED" : "ok", gz.asked, gz.hits, gz.direct, gz.unpacked, gz.tables, gz.waits);
  return failed != 0;
}
