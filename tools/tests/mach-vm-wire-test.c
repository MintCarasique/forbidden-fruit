/*
 * Test of osfmk/kern/galaxys_mach_vm_wire.h (D-067): builds every mach_vm_* message the way an iOS program sends it, lets the kernel's
 * translator work on it and compares with the layout of a kernel with 32-bit addresses; then the same for the replies.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "galaxys_mach_vm_wire.h"

static unsigned checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAILED line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* What a program sends and expects, in bytes: read out of the stubs in libsystem_kernel of iOS 6.1.3 (the receive sizes include 8 bytes
 * of trailer; a descriptor has 16 bytes in the kernel, 4 more than in the program). */
static const struct { uint32_t id, send, reply, complex_in, complex_out; } calls[] = {
    {4800, 0x34, 0x34 - 8, 0, 0}, {4801, 0x30, 0, 0, 0}, {4802, 0x38, 0, 0, 0}, {4803, 0x34, 0, 0, 0}, {4804, 0x30, 0, 0, 0}, {4805, 0x1024, 36 + 4096, 0, 0},
    {4806, 0x3c + 4, 0, 1, 0}, {4807, 0x38, 0, 0, 0}, {4808, 0x38, 0x34 - 8, 0, 0}, {4809, 0x34, 0, 0, 0}, {4810, 0x34, 0, 0, 0}, {4812, 0x38, 0, 0, 0},
    {4814, 0x28, 0, 0, 0}, {4815, 0x30, 0x90 - 8, 0, 0}, {4816, 0x30, 0x74 - 8 + 4, 0, 1}, {4818, 0x30, 0, 0, 0}, {4819, 0x30, 0, 0, 0},
};
static unsigned char m[9000], before[9000];

static void head(uint32_t id, uint32_t size, int complex) { memset(m, 0xEE, sizeof(m)); galaxys_vm_put(m, complex ? 0x80001513U : 0x1513); galaxys_vm_put(m + 4, size); galaxys_vm_put(m + 20, id); }

int main(void)
{
    unsigned c, i;
    for (c = 0; c < sizeof(calls) / sizeof(calls[0]); c++) {
        const uint32_t id = calls[c].id, size = calls[c].send;
        const struct galaxys_vm_wire *w = galaxys_vm_wire_of(id);
        uint32_t grow;
        CHECK(w != 0, "%u has no entry", id); if (!w) continue;
        CHECK(w->in_at == (calls[c].complex_in ? 52 : 32), "%u starts at %u", id, w->in_at);
        CHECK(size == w->in_at + w->in_wide * 8u + w->in_words * 4u, "%u: the table gives another size", id);
        head(id, size, calls[c].complex_in);
        for (i = 0; i < w->in_wide; i++) { galaxys_vm_put(m + w->in_at + i * 8, 0x1000 + i); galaxys_vm_put(m + w->in_at + i * 8 + 4, 0); }
        for (i = 0; i < w->in_words; i++) galaxys_vm_put(m + w->in_at + w->in_wide * 8 + i * 4, 0xA0000000U + i);
        memcpy(before, m, sizeof(m));
        /* refused and unchanged: another size, the wrong kind of message, a value above 4 GB in any place */
        galaxys_vm_put(m + 4, size - 4); CHECK(!galaxys_vm_request32(m), "%u: short message", id); CHECK(!memcmp(m + 8, before + 8, sizeof(m) - 8), "%u: changed", id);
        galaxys_vm_put(m + 4, size); galaxys_vm_put(m, galaxys_vm_get(m) ^ 0x80000000U); CHECK(!galaxys_vm_request32(m), "%u: wrong kind", id); galaxys_vm_put(m, galaxys_vm_get(before));
        for (i = 0; i < w->in_wide; i++) {
            galaxys_vm_put(m + w->in_at + i * 8 + 4, 1); CHECK(!galaxys_vm_request32(m), "%u: value %u above 4 GB", id, i); galaxys_vm_put(m + w->in_at + i * 8 + 4, 0);
            CHECK(!memcmp(m, before, sizeof(m)), "%u: changed", id);
        }
        grow = galaxys_vm_request32(m);
        CHECK(grow == w->out_wide * 4u + 1, "%u: grow %u", id, grow);
        CHECK(galaxys_vm_get(m + 4) == size - w->in_wide * 4u, "%u: new size", id);
        CHECK(!memcmp(m + 8, before + 8, w->in_at - 8), "%u: header", id);
        for (i = 0; i < w->in_wide; i++) CHECK(galaxys_vm_get(m + w->in_at + i * 4) == 0x1000 + i, "%u: value %u", id, i);
        for (i = 0; i < w->in_words; i++) CHECK(galaxys_vm_get(m + w->in_at + w->in_wide * 4 + i * 4) == 0xA0000000U + i, "%u: word %u", id, i);
        CHECK(!memcmp(m + size, before + size, sizeof(m) - size), "%u: written behind the message", id);
        CHECK(!galaxys_vm_request32(m), "%u: translated twice", id);

        /* an error reply stays as it is */
        head(id + 100, 36, 0); galaxys_vm_put(m + 32, 5); memcpy(before, m, sizeof(m));
        CHECK(galaxys_vm_reply64(m, id, 36) && !memcmp(m, before, sizeof(m)), "%u: error reply", id);
        CHECK(!calls[c].reply == !w->out_wide, "%u: reply entry", id);
        if (!calls[c].reply) continue;
        {
            const uint32_t at = calls[c].complex_out ? 52 : 36, wide = calls[c].reply, narrow = wide - w->out_wide * 4u, rest = (narrow - at) / 4 - w->out_wide;
            CHECK(w->out_at == at, "%u: reply starts at %u", id, w->out_at);
            head(id + 100, narrow, calls[c].complex_out); if (!calls[c].complex_out) galaxys_vm_put(m + 32, 0);
            for (i = 0; i < w->out_wide + rest; i++) galaxys_vm_put(m + at + i * 4, 0x90000000U + i);
            memcpy(before, m, sizeof(m));
            CHECK(!galaxys_vm_reply64(m, id, wide - 1) && !memcmp(m, before, sizeof(m)), "%u: reply without room", id);
            CHECK(galaxys_vm_reply64(m, id, wide), "%u: reply", id);
            CHECK(galaxys_vm_get(m + 4) == wide, "%u: reply size %u", id, galaxys_vm_get(m + 4));
            CHECK(!memcmp(m + 8, before + 8, at - 8), "%u: reply header", id);
            for (i = 0; i < w->out_wide; i++) CHECK(galaxys_vm_get(m + at + i * 8) == 0x90000000U + i && !galaxys_vm_get(m + at + i * 8 + 4), "%u: reply value %u", id, i);
            for (i = 0; i < rest; i++) CHECK(galaxys_vm_get(m + at + w->out_wide * 8 + i * 4) == 0x90000000U + w->out_wide + i, "%u: reply word %u", id, i);
            CHECK(!memcmp(m + wide, before + wide, sizeof(m) - wide), "%u: written behind the reply", id);
        }
    }
    for (i = 4700; i < 4900; i++) {
        int known = 0;
        for (c = 0; c < sizeof(calls) / sizeof(calls[0]); c++) known |= calls[c].id == i;
        CHECK(!!galaxys_vm_wire_of(i) == known, "call %u", i);
    }
    printf("mach-vm-wire: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
