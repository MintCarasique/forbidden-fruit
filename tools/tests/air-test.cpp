/* The answers for wifid (D-069): iokit/.../galaxys_air.h, run on the host. The offsets here are written down once more, as wifid of
 * iOS 6.1.3 reads them, not taken from the header. Usage: air-test.sh */
#include <stdio.h>
#include <stdlib.h>
#include "galaxys_air.h"

static unsigned checks, failed;
static void ok(bool good, const char *what) { ++checks; if (!good) { ++failed; printf("FAILED: %s\n", what); } }
static uint8_t room[AIR_ROOM + 64];                         /* 64 bytes behind the structure that nobody may touch */
static Air a;
static uint32_t value, length;
static const AirNet *ie;

static int get(unsigned kind, uint32_t size)
{
    memset(room, 0xA5, sizeof room); if (size <= AIR_ROOM) memset(room, 0, size);
    value = 77; length = size;
    int r = air_get(&a, kind, &value, room, &length, &ie);
    for (uint32_t i = size < 4096 ? size : 4096; i < sizeof room; i++) if (room[i] != 0xA5) { ok(false, "nothing behind the structure is touched"); break; }
    if (r == AIR_OK) ok(length <= size, "the answer fits");
    return r;
}
static void network(AirNet *n, const char *name, unsigned channel, int dbm, bool closed)
{
    memset(n, 0, sizeof *n);
    n->ssid_length = strlen(name); memcpy(n->ssid, name, n->ssid_length); n->bssid[0] = 2; n->bssid[5] = channel;
    n->channel = channel; n->dbm = dbm; n->interval = 100; n->can = closed ? 0x11 : 1; n->nrates = 2; n->rates[0] = 0x82; n->rates[1] = 108; n->ie_length = 9;
}

int main(void)
{
    int todo; AirWish w;
    memset(&a, 0, sizeof a);
    /* switched off */
    memset(room, 0, sizeof room);
    ok(air_set(&a, 10, room, 0x994, &todo, &w) == 6 && !a.scanning, "no search while off");
    ok(get(13, 0) == 0 && value == 0, "state while off");
    uint8_t power[0x18] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };
    ok(air_set(&a, 19, power, 0x10, &todo, &w) == 22 && !a.power, "a short structure is refused");
    ok(air_set(&a, 19, power, sizeof power, &todo, &w) == 0 && a.power && todo == AIR_DO_POWER, "switched on");
    ok(get(19, 0x18) == 0 && air_32(room + 4) == 1 && air_32(room + 8) == 1, "power is reported");
    /* not joined */
    ok(get(1, 32) == 6 && get(9, 6) == 6 && get(4, 16) == 6 && get(16, 0x34) == 6 && get(8, 0) == 6, "no network, no answers about it");
    ok(get(12, 5) == 0 && (room[0] & 0x0B) == 0x0B && (room[1] & 0x60) == 0x60, "TKIP, CCM, WPA and WPA2 are among the abilities");
    ok(!(room[2] & 0x40) && !(room[0] & 0x80), "many searches at once and being a base station are not");
    ok(get(27, 0x608) == 0 && air_32(room + 4) == 13 && air_32(room + 12) == 1 && air_32(room + 12 + 12 * 12) == 13, "thirteen channels");
    ok(get(27, 32) == 22, "channels do not fit");
    ok(get(43, 0x100) == 0 && !strcmp((char *) room, "galaxys 1"), "name of the driver");
    ok(get(200, 0) == 102 && get(1000000, 16) == 102, "unknown subject");
    /* a search */
    ok(get(11, 0x8C) == 5, "nothing found yet");
    ok(air_set(&a, 10, room, 0x994, &todo, &w) == 0 && todo == AIR_DO_SCAN && a.scanning, "a search starts");
    ok(air_set(&a, 10, room, 0x994, &todo, &w) == 16, "not two at a time");
    ok(get(11, 0x8C) == 16, "busy while it runs");
    network(&a.list[0], "Orchard", 1, -48, true); network(&a.list[1], "", 13, -90, false); network(&a.list[2], "12345678901234567890123456789012", 6, -61, false);
    a.count = 3; a.scanning = 0; a.noise = -92;
    for (int turn = 0; turn < 2; turn++) {
        for (unsigned i = 0; i < 3; i++) {
            memset(room, 0xA5, sizeof room); memset(room, 0, 0x8C); air_put16(room + 0x86, 0x400); air_put32(room + 0x88, 0x12345678);
            length = 0x8C;
            ok(air_get(&a, 11, &value, room, &length, &ie) == 0 && length == 0x8C, "a network");
            const AirNet *n = &a.list[i];
            ok(air_32(room + 8) == n->channel && (int16_t) air_16(room + 0x12) == n->dbm && (int16_t) air_16(room + 0x10) == -92, "channel, signal, noise");
            ok(air_16(room + 0x14) == 100 && air_16(room + 0x16) == n->can && !memcmp(room + 0x18, n->bssid, 6), "interval, abilities, address");
            ok(room[0x1E] == 2 && air_32(room + 0x20) == 1 && air_32(room + 0x24) == 54, "speeds");
            ok(room[0x5C] == n->ssid_length && !memcmp(room + 0x5D, n->ssid, n->ssid_length), "name");
            ok(ie == n && air_16(room + 0x86) == 9 && air_32(room + 0x88) == 0x12345678, "what the beacon said, and where it goes");
            ok(room[0x8C] == 0xA5, "nothing behind the structure is touched");
        }
        ok(get(11, 0x8C) == 5, "the end, then from the start");
    }
    air_put16(room + 0x86, 4); air_put32(room + 0x88, 1); length = 0x8C;
    ok(air_get(&a, 11, &value, room, &length, &ie) == 0 && !ie, "a beacon that does not fit is left out");
    ok(get(11, 0x88) == 22, "wrong size");
    /* joining */
    uint8_t j[0x1A0]; memset(j, 0, sizeof j);
    air_put32(j, 1); air_put16(j + 4, 2); air_put16(j + 6, 1); air_put16(j + 8, 8); air_put32(j + 0x0C, 7); memcpy(j + 0x10, "Orchard", 7);
    air_put32(j + 0x3C, 32); air_put32(j + 0x40, 6); for (int i = 0; i < 32; i++) j[0x48 + i] = i;
    ok(air_set(&a, 20, j, sizeof j, &todo, &w) == 0 && todo == AIR_DO_JOIN && w.ssid_length == 7 && w.upper == 8 && w.cipher == 6 && w.key_length == 32 && w.key[31] == 31, "a wish to join");
    {   /* the same order again leaves the connection alone, any other does not */
        AirWish x = w; x.bssid[0] ^= 1; ok(air_same(&w, &x), "the same network by another station");
        x = w; x.ssid[6] ^= 1; ok(!air_same(&w, &x), "another name");
        x = w; x.ssid_length--; ok(!air_same(&w, &x), "a shorter name");
        x = w; x.key[31] ^= 1; ok(!air_same(&w, &x), "another key");
        x = w; x.key_length = 0; ok(!air_same(&w, &x), "no key");
        memset(&x, 0, sizeof x); ok(!air_same(&x, &x) && !air_same(&w, &x), "no order is not the same as anything");
    }
    ok(get(21, 0) == 0 && value == 0, "no result yet");
    air_put32(j + 0x0C, 33); ok(air_set(&a, 20, j, sizeof j, &todo, &w) == 22, "a name too long");
    air_put32(j + 0x0C, 0); ok(air_set(&a, 20, j, sizeof j, &todo, &w) == 22, "no name");
    air_put32(j + 0x0C, 7); air_put32(j + 0x3C, 0x80000000U); ok(air_set(&a, 20, j, sizeof j, &todo, &w) == 22, "a key too long");
    a.joined = 1; a.now = a.list[0]; a.dbm = -50; a.rate = 54; a.result = 1;
    ok(get(1, 32) == 0 && length == 7 && !memcmp(room, "Orchard", 7), "name of our network");
    ok(get(1, 3) == 22, "name does not fit");
    ok(get(9, 6) == 0 && !memcmp(room, a.now.bssid, 6), "its address");
    ok(get(16, 0x34) == 0 && (int32_t) air_32(room + 12) == -50 && (int32_t) air_32(room + 28) == -50, "signal");
    ok(get(8, 0) == 0 && value == 54, "speed");
    ok(get(13, 0) == 0 && value == 4, "state");
    ok(get(21, 0) == 0 && value == 1, "joined");
    ok(air_set(&a, 22, room, 0, &todo, &w) == 0 && todo == AIR_DO_LEAVE, "leave");
    /* what the chip is asked for */
    { char key[65]; uint8_t n = 9; AirWish v; memset(&v, 0, sizeof v);
      v.lower = 1; ok(air_usable(&v, key, &n) && n == 0 && !key[0], "an open network");
      v.upper = 8; v.cipher = 6; v.key_length = 32; for (int i = 0; i < 32; i++) v.key[i] = (uint8_t) (i * 8 + 1);
      ok(air_usable(&v, key, &n) && n == 64 && strlen(key) == 64 && !memcmp(key, "010911", 6) && !strcmp(key + 60, "f1f9"), "the finished key as letters");
      v.upper = 2; ok(air_usable(&v, key, &n) && n == 64, "WPA");
      v.key_length = 5; v.cipher = 1; v.upper = 0; ok(!air_usable(&v, key, &n) && !n && !key[0], "WEP is refused");
      v.key_length = 32; v.cipher = 6; v.upper = 4; ok(!air_usable(&v, key, &n), "a network of a company is refused"); }
    /* the list as the chip gives it */
    { static Air b; static uint8_t c[8000]; uint32_t at = 12; memset(c, 0, sizeof c);
      const uint8_t ies[] = { 0, 2, 'H', 'i', 0x30, 4, 1, 0, 9, 9 };
      for (int i = 0; i < 3; i++) {
          uint8_t *p = c + at; const uint32_t size = i == 1 ? 128 : 140;
          air_put32(p, 109); air_put32(p + 4, size); p[8] = 2; p[13] = (uint8_t) i; air_put16(p + 14, 100); air_put16(p + 16, i ? 0x11 : 1);
          p[18] = 2; p[19] = 'H'; p[20] = 'i'; air_put32(p + 52, 2); p[56] = 0x82; p[57] = 0x0C; p[72] = (uint8_t) (i + 1); air_put16(p + 78, (uint16_t) (-40 - i));
          if (i != 1) { air_put16(p + 116, 128); air_put32(p + 120, 10); memcpy(p + 128, ies, 10); }
          at += size;
      }
      air_put32(c, at); air_put32(c + 4, 109); air_put32(c + 8, 3);
      air_read(&b, c, sizeof c);
      ok(b.count == 3 && b.next == 0, "three networks");
      ok(b.list[2].channel == 3 && b.list[2].dbm == -42 && b.list[2].bssid[5] == 2 && b.list[2].ssid_length == 2 && !memcmp(b.list[2].ssid, "Hi", 2), "the third");
      ok(b.list[0].ie_length == 10 && !memcmp(b.list[0].ie, ies, 10) && b.list[1].ie_length == 0, "elements");
      ok(b.list[0].nrates == 2 && b.list[0].can == 1 && b.list[1].can == 0x11 && b.list[0].interval == 100, "the rest");
      air_read(&b, c, 13); ok(b.count == 0, "cut off"); air_read(&b, c, 4); ok(b.count == 0, "nothing");
      for (int i = 0; i < 100000; i++) {
          static uint8_t e[1200]; const uint32_t size = 12 + rand() % 1188; uint8_t *exact = (uint8_t *) malloc(size);
          memcpy(e, c, sizeof e); for (int k = rand() % 12; k >= 0; k--) e[rand() % 430] = (uint8_t) rand();
          if (rand() & 1) e[8] = 200;
          memcpy(exact, e, size); air_read(&b, exact, size); free(exact);
          if (b.count > AIR_MAX) ok(false, "too many");
          for (uint32_t k = 0; k < b.count; k++) if (b.list[k].ssid_length > 32 || b.list[k].nrates > 15) ok(false, "within bounds");
      } }
    ok(get(106, 16) == 0 && length == 16 && (int32_t) air_32(room + 4) == -100 && (int32_t) air_32(room + 12) == -90, "how weak a network may be");
    ok(get(106, 15) == 22, "no room for that");
    /* the network we are in, as it stands in the list, with the signal of now */
    { static Air b; b.power = 1; b.noise = -92; b.count = 2;
      memcpy(b.list[0].ssid, "Orchard", 7); b.list[0].ssid_length = 7; b.list[0].channel = 1; b.list[0].dbm = -48; b.list[0].can = 0x11; b.list[0].interval = 100;
      b.list[0].nrates = 1; b.list[0].rates[0] = 0x82; b.list[0].ie_length = 3; memcpy(b.list[1].ssid, "Old Mill", 8); b.list[1].ssid_length = 8; b.list[1].dbm = -76;
      const AirNet *ie = 0; uint32_t v = 0, n = 0x8C; static uint8_t d[AIR_ROOM], f[AIR_ROOM];
      ok(air_get(&b, 103, &v, d, &n, &ie) == 6, "in no network");
      b.now = b.list[0]; b.joined = 1; b.dbm = -55;
      memset(d, 0, sizeof d); d[0x86] = 255; d[0x88] = 1; memcpy(f, d, sizeof d);
      n = 0x8C; b.scanning = 1; ok(air_get(&b, 103, &v, d, &n, &ie) == 0 && n == 0x8C && ie == &b.now && d[0x5C] == 7 && !memcmp(d + 0x5D, "Orchard", 7) && (int8_t) d[0x12] == -55, "the network we are in, also during a search");
      b.scanning = 0; n = 0x8C; ok(air_get(&b, 11, &v, f, &n, &ie) == 0 && (int8_t) f[0x12] == -48 && b.next == 1, "the first of the list"); f[0x12] = d[0x12];
      ok(!memcmp(d, f, 0x8C), "the same but for the signal");
      n = 0x8B; ok(air_get(&b, 103, &v, d, &n, &ie) == 22, "no room for it");
      uint8_t l[AIR_LINK]; air_link(l, 1, -55, 1); ok(!air_32(l) && (int32_t) air_32(l + 4) == -55 && !air_32(l + 8) && !air_32(l + 12), "the connection is there");
      air_link(l, 0, -80, 1); ok(air_32(l) == 1 && air_32(l + 8) == 1 && air_32(l + 12) == 2, "lost"); air_link(l, 0, -80, 0); ok(air_32(l) == 1 && !air_32(l + 8) && !air_32(l + 12), "left");
      static const char *const pair[][2] = { { "Joined: Orchard, not Old Mill", "Joined: xxxxxxx, not xxxxxxxx" }, { "at 192.168.1.20, mask 255.255.255.0", "at xxx.xxx.x.xx, mask xxx.xxx.xxx.x" },
          { "bssid 0:1a:2b:3:ff:C0.", "bssid x:xx:xx:x:xx:xx." }, { "version 1.2.3 at 12:30:45", "version 1.2.3 at 12:30:45" }, { "WiFi:[819763434.602635]: error -3905", "WiFi:[819763434.602635]: error -3905" },
          { "", "" }, { "OrchardOrchard", "xxxxxxxxxxxxxx" }, { "Orchar", "Orchar" }, { "1.2.3.4.5", "x.x.x.x.5" }, { "1.2.3.", "1.2.3." } };
      for (auto &p : pair) { char *t = strdup(p[0]); air_mask(&b, t); ok(!strcmp(t, p[1]), p[0]); free(t); }
      b.count = 200; for (int i = 0; i < 40; i++) b.list[i].ssid_length = 255;
      for (int i = 0; i < 20000; i++) { char *t = (char *) malloc(41); int k = rand() % 41; for (int j = 0; j < k; j++) t[j] = "0123456789abcdf.:.:Orchard "[rand() % 27]; t[k] = 0; air_mask(i & 1 ? &b : 0, t); if (strlen(t) != (size_t) k) ok(false, "the same length"); free(t); } }
    /* nonsense of every size */
    srand(1);
    for (int i = 0; i < 200000; i++) {
        uint32_t size = rand() % 5 ? rand() % 0x700 : rand() % 3 ? rand() % 6000 : 0xFFFFFFFFU - rand() % 9;
        unsigned kind = rand() % 130;
        a.joined = rand() & 1; a.scanning = !(rand() % 9);
        (void) get(kind, size);
        for (int k = 0; k < 0x1A0; k++) room[k] = rand() % 3 ? 0 : rand();
        (void) air_set(&a, kind, room, size, &todo, &w);
        if (a.next > a.count || w.key_length > 64 || (todo == AIR_DO_JOIN && w.ssid_length > 32)) ok(false, "within bounds");
    }
    printf("air-test: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
