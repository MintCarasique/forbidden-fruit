// Host test of the way of a file through a FAT32 table (D-094): galaxys_fat.h out of the patches, against files laid out by chance.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include "galaxys_fat.h"

static unsigned checks, failed;
#define CHECK(x) do { ++checks; if (!(x)) { ++failed; printf("line %d: %s\n", __LINE__, #x); } } while (0)
static std::vector<uint32_t> table;
static unsigned reads, broken = ~0U;
static bool read(void *, uint32_t n, uint8_t *to) { ++reads; if (n == broken || n * 128 + 128 > table.size()) return false; memcpy(to, &table[n * 128], 512); return true; }

int main()
{
    std::mt19937 dice(1);
    for (unsigned round = 0; round < 300; ++round) {
        table.assign(128 * 256, 0);
        std::vector<uint32_t> file;                             // its clusters in their order
        const unsigned pieces = 1 + dice() % 12;
        uint32_t at = 2 + dice() % 300;
        for (unsigned p = 0; p < pieces; ++p) { const unsigned n = 1 + dice() % 700; for (unsigned i = 0; i < n; ++i) file.push_back(at++); at += 1 + dice() % 500; }
        if (round & 1) {                                        // a piece may lie before the one it follows
            std::vector<uint32_t> turned(file.begin() + (long) (file.size() / 2), file.end()); turned.insert(turned.end(), file.begin(), file.begin() + (long) (file.size() / 2)); file = turned;
        }
        for (size_t i = 0; i < file.size(); ++i) table[file[i]] = (i + 1 < file.size() ? file[i + 1] : 0x0FFFFFFFU) | (dice() & 0xF0000000U);
        const uint32_t most = 1 + dice() % 256;
        GsdTable t; memset(&t, 0, sizeof(t)); reads = 0;
        std::vector<uint32_t> got;
        uint32_t c = file[0], next = 0; unsigned runs = 0, jumps = 1; bool good = true;
        for (size_t i = 1; i < file.size(); ++i) jumps += file[i] != file[i - 1] + 1;
        while (got.size() < file.size() && good) {
            const uint32_t n = gsd_table_run(&t, c, most, read, 0, &next);
            good = n && n <= most; for (uint32_t i = 0; i < n; ++i) got.push_back(c + i);
            c = next; ++runs;
        }
        CHECK(good && got == file && next == 0x0FFFFFFFU);
        CHECK(runs <= file.size() / most + jumps);
        CHECK(reads <= file.size() / 128 + 2 * jumps);          // not one for each cluster
    }
    {   // the program of the modem, 10 MB in clusters of one sector, in one piece
        table.assign(128 * 256, 0); for (uint32_t i = 0; i < 20480; ++i) table[1000 + i] = i == 20479 ? 0x0FFFFFF8U : 1001 + i;
        GsdTable t; memset(&t, 0, sizeof(t)); reads = 0; uint32_t c = 1000, n = 0, runs = 0;
        while (n < 20480) { const uint32_t r = gsd_table_run(&t, c, 256, read, 0, &c); if (!r) break; n += r; ++runs; }
        CHECK(n == 20480 && runs == 80 && reads == 161);
    }
    {   // what must not be followed
        table.assign(256, 0); GsdTable t; uint32_t next;
        memset(&t, 0, sizeof(t)); CHECK(!gsd_table_run(&t, 0, 8, read, 0, &next) && !gsd_table_run(&t, 1, 8, read, 0, &next) && !gsd_table_run(&t, 0x0FFFFFF8U, 8, read, 0, &next));
        broken = 0; CHECK(!gsd_table_run(&t, 5, 8, read, 0, &next) && !t.kept);
        broken = ~0U; table[5] = 6; table[6] = 0; CHECK(gsd_table_run(&t, 5, 8, read, 0, &next) == 2 && next == 0);     // a hole: the next step refuses it
        CHECK(!gsd_table_run(&t, next, 8, read, 0, &next));
    }
    printf("%u checks, %u failed\n", checks, failed);
    return failed != 0;
}
