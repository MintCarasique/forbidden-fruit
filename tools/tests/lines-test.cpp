// Host test of the lines between iOS and the terminal of the modem (galaxys_lines.h out of the patches, D-089), against pretend modems:
// with a multiplexer, with one that refuses, says nothing or has too few lines, and without any. Built by lines-test.sh.
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>
static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; if (failed < 30) printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)
static std::string logged;
static void gln_log(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void gln_log(const char *f, ...) { char t[600]; va_list a; va_start(a, f); int n = vsnprintf(t, sizeof t, f, a); va_end(a); CHECK(n < 420); logged += t; }
#include "galaxys_hide.h"
#include "galaxys_lines.h"
typedef std::string S;

static GLn g; static uint32_t now;
static S hide(const S &s) { char t[300]; galaxys_hide(t, sizeof t, s.data(), s.size()); return t; }

/* ---- the modem ---- */
enum Kind { REAL, REFUSES, SILENT, FEW, NONE, DUMB };         /* DUMB: as the phone, run 0186: never ask it for the multiplexer */
struct Modem {
    Kind kind; bool open = false, mux = false, noise = false;
    S to_us;                                    // on its way
    S typed[70], text[70]; bool there[70] = {}, message[70] = {}, quiet[70] = {};
    std::vector<std::pair<unsigned, S>> asked;  // every command and its line
    std::vector<std::pair<uint32_t, std::pair<unsigned, S>>> later;
    unsigned csq = 99, csqs = 0, names = 0; S name; bool codes = true;     /* takes codes: in plain letters only */
     unsigned at_once = 0, most_at_once = 0, ready_lines = 0, ended = 0;
    S f; bool in = false;
    void frame(unsigned line, uint8_t kind, const S &d, bool command = false)
    {
        S h; h += (char) (line << 2 | 1 | (command ? 2 : 0)); h += (char) kind;
        if (d.size() < 128 && rand() % 8) h += (char) (d.size() << 1 | 1); else { h += (char) (d.size() << 1); h += (char) (d.size() >> 7); }
        uint8_t c = gln_check((const uint8_t *) h.data(), h.size());
        to_us += S(1 + rand() % 3, '\xF9') + h + d + (char) c + '\xF9';
    }
    void say(unsigned line, const S &t) { if (!mux) { to_us += t; return; } for (size_t k = 0; k < t.size(); ) { size_t n = 1 + rand() % 400; frame(line, 0xEF, t.substr(k, n)); k += n; } }
    void command(unsigned line, const S &c)
    {
        if (c == "ATE0") { quiet[line] = true; say(line, "\r\nOK\r\n"); return; }
        CHECK(quiet[line]);
        if (c.compare(0, 8, "AT+CMUX=") == 0) {
            CHECK(!mux && c == "AT+CMUX=0,0,,1500" && kind != DUMB);
            if (kind == NONE) { say(line, "\r\nERROR\r\n"); return; }
            say(line, "\r\nOK\r\n"); mux = true; return;
        }
        asked.push_back({ line, c });
        if (++at_once > most_at_once) most_at_once = at_once;
        S a = "\r\nOK\r\n";
        if (c == "at+cpin?") a = "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n";
        if (c == "at+cgsn") a = "\r\n356938035643809\r\n\r\nOK\r\n";
        if (c.compare(0, 8, "at+xcops") == 0) a = "\r\n+CME ERROR: 11\r\n";
        if (kind == NONE && c.compare(0, 8, "at+cfun=") == 0) a = "\r\nERROR\r\n";
        if (c == "at+creg?") a = "\r\n+CREG: 2,1,\"00A5\",\"01A2B3C4\"\r\n\r\nOK\r\n";
        if (c == "at+cmgl") a = "\r\n+CMGL: 1,1,,23\r\n0791947106004034040C9194\r\n\r\nOK\r\n";
        if (c.compare(0, 8, "at+cmgs=") == 0) { message[line] = true; say(line, "\r\n> "); return; }
        if (c == "at+never") { --at_once; return; }
        if (c == "at+csq") { a = "\r\n+CSQ: " + std::to_string(csq) + ",99\r\n\r\nOK\r\n"; asked.pop_back(); ++csqs; }
        if (c.compare(0, 3, "atd") == 0 && c.back() == '#') a = "\r\nERROR\r\n";
        if (c.compare(0, 10, "at+cusd=1,") == 0 && (!codes || c.find('#') == S::npos)) a = "\r\n+CME ERROR: 100\r\n";
        if (c == "at+cops=3,0;+cops?;+cops=3,2") { a = "\r\n+COPS: 0,0,\"" + name + "\",2\r\n\r\nOK\r\n"; asked.pop_back(); ++names; }
        if (c == "at+xcops=7") a = "\r\n+XCOPS: 7,\"\",3\r\n\r\nOK\r\n";
        if (c == "at+ccid") a = "\r\nOK\r\n";
        if (c == "at+xpincnt") a = "\r\n+XPINCNT: 3, 3, 10, 10\r\n\r\nOK\r\n";
        later.push_back({ now + rand() % 300, { line, a } });
    }
    void bytes(unsigned line, const S &d)
    {
        for (char c : d) {
            if (message[line]) { if (c != 0x1A) { text[line] += c; continue; } message[line] = false; later.push_back({ now + 5, { line, "\r\n+CMGS: 7\r\n\r\nOK\r\n" } }); continue; }
            if (!quiet[line]) say(line, S(1, c));
            if (c == '\r') { S t; t.swap(typed[line]); if (!t.empty()) command(line, t); } else typed[line] += c;
        }
    }
    void hear(const uint8_t *d, uint32_t n)
    {
        for (; n--; ++d) {
            if (!open) continue;
            if (!mux) { bytes(0, S(1, (char) *d)); continue; }
            if (kind == SILENT) continue;
            uint8_t c = *d;
            if (!in) { CHECK(c == 0xF9); in = true; continue; }
            if (f.empty() && c == 0xF9) continue;
            f += (char) c;
            const uint8_t *h = (const uint8_t *) f.data();
            if (f.size() < 4) continue;
            uint32_t head = h[2] & 1 ? 3 : 4, k = h[2] & 1 ? h[2] >> 1 : h[2] >> 1 | h[3] << 7;
            if (f.size() < head + k + 1) continue;
            CHECK(gln_check(h, head) == h[head + k] && (h[0] & 3) == 3); S data = f.substr(head, k);
            unsigned line = h[0] >> 2; uint8_t kind_ = h[1]; f.clear(); in = false;
            if (kind_ == 0x3F) { bool good = kind == REAL || (kind == FEW && line < 5); if (kind == REFUSES) good = false; there[line] = good; frame(line, good ? 0x73 : 0x1F, ""); if (good && line) frame(0, 0xEF, S("\xE3\x05") + (char) (line << 2 | 3) + "\x0D", true); continue; }
            if (kind_ == 0xEF && line == 0 && data == "\xC3\x01") { mux = false; ++ended; continue; }
            CHECK(kind_ == 0xEF && there[line]);
            if (line == 0) { if ((uint8_t) data[0] == 0xE3) { CHECK(data.size() == 4); ++ready_lines; } else CHECK((uint8_t) data[0] == 0xE1); } else bytes(line, data);
        }
    }
    void time() { for (size_t i = 0; i < later.size(); ) if (now >= later[i].first) { say(later[i].second.first, later[i].second.second); --at_once; later.erase(later.begin() + i); } else ++i; }
};
static Modem *m; static uint32_t open_at; static unsigned opened; static int radio;
static void run(uint32_t ms)
{
    for (const uint32_t end = now + ms; (int32_t) (now - end) < 0; now += 1 + rand() % 8) {
        if (open_at && now >= open_at) { open_at = 0; ++opened; m->open = true; CHECK(!m->mux || m->kind == SILENT); m->mux = false; m->in = false; m->f.clear(); for (auto &t : m->typed) t.clear(); for (bool &q : m->quiet) q = false; gln_opened(&g, now); }
        m->time();
        while (!m->to_us.empty() && rand() % 5) { size_t n = 1 + rand() % 60; if (n > m->to_us.size()) n = m->to_us.size(); S d = m->to_us.substr(0, n); m->to_us.erase(0, n); gln_heard(&g, (const uint8_t *) d.data(), n); }
        gln_step(&g, now);
        uint8_t d[1500]; uint32_t n = gln_take(&g.out, d, 1 + rand() % 1500); if (n) m->hear(d, n);
        if (g.reopen) { g.reopen = false; m->open = false; m->to_us.clear(); open_at = now + 1000; }
        if (g.radio >= 0) { radio = g.radio; g.radio = -1; }
    }
}
static void write(unsigned i, const S &t) { CHECK(gln_room(&g.line[i].from_ios) >= t.size()); gln_put(&g.line[i].from_ios, t.data(), t.size()); }
static S read(unsigned i) { S s; uint8_t c; while (gln_take(&g.line[i].to_ios, &c, 1)) s += (char) c; return s; }
static S talk(unsigned i, const S &t, uint32_t ms = 900) { write(i, t + "\r"); run(ms); return read(i); }

static S code(const S &t, int alphabet, const S &whole = "", uint32_t kind = 0x0C08)
{
    (void) read(1); if (!whole.empty()) gln_code(&g, kind, (const uint8_t *) whole.data(), whole.size());
    m->to_us += "\r\n+CUSD: 0,\"" + t + "\"," + std::to_string(alphabet) + "\r\n"; run(700); S r = read(1);
    return t.empty() ? "" : r.size() > 4 ? r.substr(2, r.size() - 4) : r;
}
int main()
{
    srand(5);
    CHECK(gln_check((const uint8_t *) "\x03\x3F\x01", 3) == 0x1C);              /* the example everybody has: F9 03 3F 01 1C F9 */
    CHECK(hide("at+cpin=\"1234\"") == "at+cpin=#" && hide("AT+CPIN=\"1234\",\"5678\"\rAT") == "AT+CPIN=#|AT" && hide("+CPIN: SIM PIN") == "+CPIN: SIM PIN" && hide("at+clck=\"SC\",0,\"1234\"") == "at+clck=#");
    CHECK(hide("0791947106004034040C9194") == "#" && hide("+xdrv=10,6 25327") == "+xdrv=10,6 #" && hide("deadbeef cafe") == "deadbeef cafe" && hide("00a40004027FFF00") == "#");
    for (Kind kind : { REAL, REFUSES, SILENT, FEW, NONE, DUMB }) for (int again = 0; again < 6; ++again) {
        g = GLn(); logged.clear(); now = rand() % 2 ? 0xFFFFF000u : 100; now = 100; radio = -1; opened = 0; Modem modem{}; modem.kind = kind; m = &modem;
        gln_begin(&g); g.no_mux = kind == DUMB; strcpy(g.line[1].name, "call"); strcpy(g.line[2].name, "reg"); strcpy(g.line[3].name, "sms");
        gln_line_used(&g, 0, true); write(0, "at\r"); run(500); CHECK(!g.alive && read(0).empty() && modem.asked.empty());
        open_at = now + 1; while (!g.alive && now < 100000) run(1);
        const size_t early = modem.asked.size(); run(400); CHECK(early == 0 && modem.asked.empty()); run(60000);       /* not before iOS knows */
        CHECK(g.alive && g.state == (kind == REAL ? GLN_MUX : GLN_QUEUE)); CHECK(opened == (kind == REAL || kind == NONE || kind == DUMB ? 1u : 2u));
        if (kind == REAL) CHECK(modem.ready_lines == GLN_REAL && g.granted == GLN_REAL);
        CHECK(read(0) == "\r\nOK\r\n" && modem.asked.size() == 1);              /* what was asked before is not lost */
        CHECK(talk(0, "at+cmux=0,0,0,1500") == "\r\nOK\r\n" && modem.asked.size() == 1); gln_line_used(&g, 0, false);
        for (unsigned i : { 1, 2, 3 }) gln_line_used(&g, i, true);
        modem.asked.clear();
        CHECK(talk(1, "at+cpin?") == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n"); CHECK(talk(2, "at+xcops=8") == "\r\n+CME ERROR: 11\r\n"); CHECK(talk(3, "at+cgsn") == "\r\n356938035643809\r\n\r\nOK\r\n");
        CHECK(talk(3, "at+cmgl") == "\r\n+CMGL: 1,1,,23\r\n0791947106004034040C9194\r\n\r\nOK\r\n" || kind != REAL); CHECK(logged.find("356938") == S::npos && logged.find("07919471") == S::npos);
        /* ours, mixed with others */
        modem.asked.clear();
        CHECK(talk(1, "at+xdrv=0,1,2,3") == "\r\nOK\r\n" && talk(1, "at+xdrv=10,6") == "\r\nERROR\r\n" && talk(1, "at+xdrv=5,3,1;+xpow=0") == "\r\nOK\r\n" && modem.asked.empty());
        CHECK(talk(2, "at+xemc=1;+creg=2;+xtrlev=1;+cgreg=2") == "\r\nOK\r\n"); CHECK(modem.asked.size() == 1 && modem.asked[0].second == "at+creg=2;+cgreg=2");
        CHECK(talk(1, "at+cops=1,0,\"a;+xdrv=1\"") == "\r\nOK\r\n" && modem.asked.back().second == "at+cops=1,0,\"a;+xdrv=1\""); CHECK(talk(1, "atd+15550123456;") == "\r\nOK\r\n" && modem.asked.back().second == "atd+15550123456;");
        {   /* the radio: the modem does it, or another way is taken */
            const S r = kind == NONE ? "\r\nERROR\r\n" : "\r\nOK\r\n"; const bool k = kind == NONE;
            CHECK(radio == -1 && talk(1, "at+cfun=1") == r && radio == (k ? 1 : -1) && talk(1, "at+cfun=4") == r && radio == (k ? 0 : -1)); radio = -1; CHECK(talk(1, "at+cfun=6") == r && radio == -1); }
        /* the lines for packets are not the modem's */
        { gln_line_used(&g, 12, true); const size_t n = modem.asked.size(); CHECK(talk(12, "ate0") == "\r\nOK\r\n" && talk(12, "at+cgdata=\"M-RAW_IP\",1") == "\r\nERROR\r\n" && modem.asked.size() == n); gln_line_used(&g, 12, false); }
        /* the text of a message */
        modem.asked.clear(); write(3, "at+cmgs=23\r"); run(500); S p = read(3); CHECK(p == "\r\n> " && g.line[3].prompt); write(1, "at+cpin?\r"); write(3, "0001000B91\x1A"); run(1500);
        CHECK(read(3) == "\r\n+CMGS: 7\r\n\r\nOK\r\n" && read(1) == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n"); { S t; for (auto &x : modem.text) t += x; CHECK(t == "0001000B91"); }
        /* news */
        CHECK(talk(3, "at+cnmi=1,2,2,1") == "\r\nOK\r\n");
        if (kind == REAL) { modem.say(2, "\r\n+CREG: 1,\"00A5\",\"01A2\"\r\n"); modem.say(1, "\r\nRING\r\n"); modem.say(3, "\r\n+CMT: ,23\r\n0791947106004034\r\n"); }
        else modem.to_us += "\r\n+CREG: 1,\"00A5\",\"01A2\"\r\n\r\nRING\r\n\r\n+CMT: ,23\r\n0791947106004034\r\n";
        run(900); CHECK(read(2) == "\r\n+CREG: 1,\"00A5\",\"01A2\"\r\n" && read(1) == "\r\nRING\r\n"); { S t = read(3); CHECK(t.find("+CMT: ,23\r\n") != S::npos && t.find("0791947106004034\r\n") != S::npos); }
        /* everybody at once, very much */
        modem.asked.clear(); modem.most_at_once = 0; S want[4], have[4];
        for (int k = 0; k < 40; ++k) { for (unsigned i : { 1, 2, 3 }) { if (rand() % 3) { write(i, "at+cpin?\r"); want[i] += "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n"; } else { write(i, "at+xdrv=1\rat+cgsn\r"); want[i] += "\r\nOK\r\n\r\n356938035643809\r\n\r\nOK\r\n"; } } run(rand() % 700); for (unsigned i : { 1, 2, 3 }) have[i] += read(i); }
        run(60000); for (unsigned i : { 1, 2, 3 }) { have[i] += read(i); CHECK(have[i] == want[i]); CHECK(!g.line[i].lost); }
        CHECK(kind == REAL ? modem.most_at_once > 1 : modem.most_at_once == 1);
        /* silence ends after a while; rubbish between frames does no harm */
        if (kind == REAL) modem.to_us += S("garbage\xF9\x05\xEF\xFF\xFF\xF9\xF9", 14);
        CHECK(talk(2, "at+never", 31000) == "\r\nERROR\r\n"); CHECK(talk(2, "at+cpin?") == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n"); CHECK(talk(1, "at+creg?") == "\r\n+CREG: 2,1,\"00A5\",\"01A2B3C4\"\r\n\r\nOK\r\n");
        CHECK(talk(2, "at+never", 5000) == ""); run(2000); CHECK(read(2) == "\r\nERROR\r\n" && talk(1, "at+cpin?") == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n" && g.alive);
        gln_line_used(&g, 7, true); { const size_t n = modem.asked.size(); CHECK(talk(7, "at+xlgexti=1") == "\r\nOK\r\n" && modem.asked.size() == n); } gln_line_used(&g, 7, false);
        CHECK(logged.find("01A2B3C4") == S::npos && logged.find("15550") == S::npos);
        /* how strong the signal is */
        CHECK(talk(2, "at+xsigstr=1") == "\r\nOK\r\n"); gln_signal(&g, 2, -80); run(50); CHECK(read(2) == "\r\n+XSIGSTR: 2,36,33\r\n"); gln_signal(&g, 2, -80); run(50); CHECK(read(2) == ""); gln_signal(&g, 0, -113); run(50); CHECK(read(2) == "\r\n+XSIGSTR: 0,0\r\n");
        CHECK(talk(2, "at+xsigstr=1") == "\r\nOK\r\n\r\n+XSIGSTR: 0,0\r\n"); gln_signal(&g, 0, -40); run(50); CHECK(read(2) == "\r\n+XSIGSTR: 0,63\r\n"); CHECK(talk(2, "at+xsigstr=0") == "\r\nOK\r\n"); gln_signal(&g, 0, -60); run(50); CHECK(read(2) == "");
        if (kind != REAL) {
            /* "choose by yourself" is what it does; after a choice by hand (above) the modem hears it once */
            CHECK(talk(2, "at+cops=0") == "\r\nOK\r\n" && modem.asked.back().second == "at+cops=0"); modem.asked.clear();
            CHECK(talk(2, "at+cops=0", 300) == "\r\nOK\r\n" && modem.asked.empty()); run(1500); CHECK(read(2) == "\r\n+CREG: 1,\"00A5\",\"01A2\"\r\n");
            CHECK(talk(2, "at+cops=3,2") == "\r\nOK\r\n" && modem.asked.size() == 1); CHECK(talk(1, "at+xcfc") == "\r\nERROR\r\n" && talk(2, "at+xmer=0") == "\r\nOK\r\n" && modem.asked.size() == 1);
            /* an OK too many in the news, and the answers stay with their questions */
            write(1, "at+xpincnt\r"); while (modem.asked.size() < 2) run(1);
            modem.to_us += "\r\n+XLOCK: \r\n\r\n+XSIM: 7\r\n\r\nOK\r\n"; const uint32_t t0 = now; for (auto &x : modem.later) x.first = t0 + 1500;
            write(1, "at+cpin?\r"); run(1000); CHECK(read(1) == "\r\n+XLOCK: \r\n\r\n+XSIM: 7\r\n"); run(2000); CHECK(read(1) == "\r\n+XPINCNT: 3, 3, 10, 10\r\n\r\nOK\r\n\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n");
            CHECK(talk(1, "at+ccid", 3500) == ""); run(2000); CHECK(read(1) == "\r\nOK\r\n" && talk(1, "at+cpin?") == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n");       /* that OK was all */
            /* no news about the strength: it is asked, and only then */
            modem.csq = 99; CHECK(talk(2, "at+xsigstr=1") != ""); gln_signal(&g, 2, -80); run(100); (void) read(2); const unsigned q = modem.csqs; run(13000); CHECK(modem.csqs == q && read(2) == "");
            run(6000); CHECK(modem.csqs == q + 1 && read(2) == ""); modem.csq = 21; run(12000); CHECK(read(2) == "\r\n+XSIGSTR: 2,45,33\r\n"); gln_signal(&g, 0, 0); run(50); CHECK(read(2) == "\r\n+XSIGSTR: 0,39\r\n"); run(30000); CHECK(read(2) == "");
            CHECK(talk(2, "at+xsigstr=0") == "\r\nOK\r\n"); const unsigned r = modem.csqs; run(30000); CHECK(modem.csqs == r); modem.asked.clear();
            /* codes: iOS dials them, the modem gets +CUSD; the PIN never leaves as one */
            CHECK(talk(1, "atd*100#") == "\r\nOK\r\n" && modem.asked.size() == 1 && modem.asked[0].second == "at+cusd=1,\"*100#\",15"); modem.asked.clear();
            CHECK(talk(1, "ATD*#21#") == "\r\nOK\r\n" && modem.asked[0].second == "at+cusd=1,\"*#21#\",15"); modem.asked.clear();
            modem.codes = false; CHECK(talk(1, "atd#1#") == "\r\n+CME ERROR: 100\r\n" && modem.asked.size() == 1); modem.asked.clear(); modem.codes = true;
            CHECK(talk(1, "at+cusd=1,\"3123\", 15") == "\r\nOK\r\n" && modem.asked[0].second == "at+cusd=1,\"1#\",15"); modem.asked.clear();       /* an answer to a menu */
            for (const char *odd : { "at+cusd=1,\"312\", 15", "at+cusd=1,\"0423\", 15", "at+cusd=1,\"x\"", "at+cusd=1,\"22\", 15" }) { (void) talk(1, odd); CHECK(modem.asked[0].second == odd); modem.asked.clear(); }
            CHECK(talk(1, "atd**04*1234*5678*5678#") == "\r\nERROR\r\n" && modem.asked.size() == 1 && modem.asked[0].second == "atd**04*1234*5678*5678#"); modem.asked.clear();
            CHECK(hide("+CUSD: 0,\"4C6162004C61\",15") == "+CUSD: 0,\"h12\",15" && hide("+cusd: 1,\"You have 12.30, call 555\",15") == "+cusd: 1,\"t24\",15" && hide("+CUSD: 2") == "+CUSD: 2" && hide("+CUSD: 0,\"Money 12") == "+CUSD: 0,\"t8\"" && hide("+CUSD: 0,\"" + S(150, 'z')) == "+CUSD: 0,\"t150\"");
            CHECK(hide("atd**04*1234*5678*5678#") == "atd**0#" && hide("dial \"**05*1#\" ()") == "dial \"**0#");
            CHECK(talk(1, "atd*31#15550123456;") == "\r\nOK\r\n" && modem.asked[0].second == "atd*31#15550123456;"); modem.asked.clear();
            CHECK(talk(1, "atd*" + S(190, '1') + "#", 1500) == "\r\nERROR\r\n" && modem.asked[0].second[2] == 'd'); modem.asked.clear();
            modem.to_us += "\r\n+CUSD: 0,\"41\",15\r\n"; run(200); (void) talk(1, "at+cusd=1"); (void) read(1); modem.asked.clear();
            CHECK(code("hello", 15) == "+CUSD: 0,\"E8329BFD06\",15" && code("Lab", 72) == "+CUSD: 0,\"004C00610062\",72" && code("Lab", 0xF4) == "+CUSD: 0,\"4C6162\",244" && code("@$_", 15) == "+CUSD: 0,\"004104\",15");
            {
                const S cyr("\x04\x11\x04\x22\x04\x3B\x00\x20\x00\x35", 10), before = "\x04\x11\x04\x22\x04\x3B", want = "+CUSD: 0,\"041104220" "43B00200035\",72";
                const auto message = [](const S &head, const S &t, size_t n, char fill = 0) { S w = head + t; w.resize(n, fill); return w; };
                CHECK(code(before, 72, message("\x01\x48\x0A", cyr, 261)) == want);
                CHECK(code(before, 72, message(S("\x01\x48\x0A\x00", 4), cyr, 261)) == want);              /* a length of two bytes */
                CHECK(code(before, 72, message(S("\x48\x01\x00\x01\x48\x0A", 6), cyr, 261)) == want);
                CHECK(code(before, 72, message("\x01\x48\x0A", cyr, 261, 7)) == want);                      /* rubbish after it */
                CHECK(code(before, 72, message("\x01\x02\x03", cyr, 261)) == want);                        /* no length anywhere */
                CHECK(code("??", 72, message("\x01\x48\x0A", cyr, 261)) == want && code("", 72, message("\x01\x48\x0A", cyr, 261)) == "");
                CHECK(code(before, 72, S("\x01", 1)) == "+CUSD: 0,\"04110422043B\",72" && code(before, 72) == "+CUSD: 0,\"04110422043B\",72");
                CHECK(code("hello", 15, message("\x01\x0F\x05", "\xE8\x32\x9B\xFD\x06", 261)) == "+CUSD: 0,\"E8329BFD06\",15");
                /* as the phone has it (run 0193): the length counts one byte more, and something follows the text */
                CHECK(code(before, 72, message(S("\x0B\x0B", 2), cyr + "\x0D\x01\x48\x30", 261), 0x0C0A) == want && code(before, 72, message(S("\x0A\x0B", 2), cyr + "\x0D\x01", 261, 9), 0x0C0A) == want);
                CHECK(code("hello", 15, message("\x06\x0B", "\xE8\x32\x9B\xFD\x06zz", 261), 0x0C0A) == "+CUSD: 0,\"E8329BFD06\",15");
                CHECK(code("\xE8\x32\x9B\xFD\x06", 15, message("\x06\x0B", "\xE8\x32\x9B\xFD\x06zz", 261), 0x0C0A) == "+CUSD: 0,\"E8329BFD06\",15" && code("\xE8\x32\x9B\xFD\x06", 15, message("\x05\x0B", "\xE8\x32\x9B\xFD\x06zz", 261), 0x0C0A) == "+CUSD: 0,\"E8329BFD06\",15");
                CHECK(code(before, 72, message(S("\x00\x0B", 2), cyr, 261), 0x0C0A) == want);
                CHECK(code(S(1, 4) + "x", 72, message("\x01\x48\xB6", S(182, 4), 261)).size() == 9 + 1 + 364 + 4);
                gln_code(&g, 0x0C08, (const uint8_t *) "\1\2\3", 3); modem.to_us += "\r\n+CUSD: 2\r\n"; run(200); CHECK(read(1) == "\r\n+CUSD: 2\r\n" && !g.whole_n);
                for (unsigned k = 0; k < 300; ++k) { S w, a; for (unsigned i = rand() % 330; i--; ) w += (char) (rand() % 6 ? rand() : 0x48); for (unsigned i = rand() % 200; i--; ) { const char c = (char) (1 + rand() % 255); a += c == '\r' || c == '\n' ? 'x' : c; } const S r = code(a, k % 3 ? 72 : 15, w, k % 2 ? 0x0C0A : 0x0C08); CHECK(a.empty() || (r.size() > 14 && r.size() < 700)); }
            }
            /* the name of the network: asked by the kernel, three times at most, and given to iOS where the modem has an empty one */
            (void) read(2); CHECK(talk(2, "at+xcops=7") == "\r\n+XCOPS: 7,\"\",3\r\n\r\nOK\r\n"); run(90000); CHECK(modem.names == 3 && !g.name[0]);
            modem.to_us += "\r\n+CREG: 2\r\n"; run(100); CHECK(read(2) == "\r\n+CREG: 2\r\n"); modem.name = "Lab net"; run(30000); CHECK(modem.names == 3);
            modem.to_us += "\r\n+CREG: 5,\"00A5\",\"01A2\"\r\n"; run(3000); CHECK(modem.names == 3); (void) read(2); run(9000); CHECK(modem.names == 4 && read(2) == "\r\n+CREG: 5,\"00A5\",\"01A2\"\r\n");
            CHECK(talk(2, "at+xcops=7") == "\r\n+XCOPS: 7,\"\",3\r\n\r\nOK\r\n"); modem.asked.clear();
            for (const char *k : { "9", "6", "8", "5" }) CHECK(talk(2, S("at+xcops=") + k + ",\"00101\",\"00A5\"") == "\r\nOK\r\n");
            for (const char *k : { "2", "1" }) CHECK(talk(2, S("at+xcops=") + k + ",\"00101\",\"00A5\"") == S("\r\n+XCOPS: ") + k + ",\"4C6162206E6574\"\r\n\r\nOK\r\n");
            CHECK(modem.asked.empty()); run(60000); CHECK(modem.names == 4 && read(2) == "");
            for (int k = 0; k < 2; ++k) { modem.to_us += "\r\n+CREG: 2\r\n"; run(100); modem.name = k ? "00101" : "4C6162"; modem.to_us += "\r\n+CREG: 1\r\n"; run(12000); CHECK(S(g.name) == (k ? "" : "4C6162")); }
            (void) read(2); CHECK(talk(2, "at+xcops=9,\"00101\",\"00A5\"") == "\r\n+CME ERROR: 11\r\n");                       /* no name yet: as the modem says */
            { S n = "+COPS: 0,2,\"00101\",2"; strcpy(g.name, "4C6162"); gln_other_network(&g, n.c_str()); CHECK(!g.name[0]); strcpy(g.name, "4C6162"); gln_other_network(&g, n.c_str()); CHECK(g.name[0]); gln_other_network(&g, "+COPS: 0"); gln_other_network(&g, "+COPS: 0,0,\"Lab\",2"); CHECK(g.name[0]); gln_other_network(&g, "+COPS: 0,2,\"001012\",2"); CHECK(!g.name[0] && !g.name_tries); }
            modem.to_us += "\r\n+CREG: 2\r\n"; run(100); (void) read(2); modem.asked.clear();
            /* a reset while the terminal is well: it stays open, and the late answer of before goes to nobody */
            const unsigned o = opened; write(3, "at+cmgl\r"); while (modem.asked.empty()) run(1);
            for (auto &x : modem.later) x.first = now + 3000;
            gln_reset(&g, now); CHECK(!g.alive); write(1, "at+cpin?\r"); run(2500); CHECK(!g.alive); run(2500); CHECK(g.alive && opened == o && read(3) == "" && read(1) == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n");
            write(3, "at+never\r"); run(50); gln_reset(&g, now); run(30000); CHECK(g.alive && opened == o + 1); (void) read(3); CHECK(talk(3, "at+cpin?") == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n");
        }
        /* iOS resets the modem: everything from the beginning, and it works as before */
        { const unsigned o = opened, e = modem.ended; write(3, "at+never\r"); run(50); gln_again(&g, now); CHECK(!g.alive); run(30000); CHECK(g.alive && opened == o + 1 && modem.ended == e + (kind == REAL)); (void) read(3); CHECK(talk(1, "at+cpin?") == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n"); CHECK(talk(3, "at+cpin?") == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n"); }
        /* three times nothing: from the beginning */
        { const unsigned o = opened; write(2, "at+never\rat+never\rat+never\r"); run(17000); CHECK(g.alive && opened == o); run(3000); CHECK(!g.alive || opened == o + 1); run(20000); CHECK(g.alive && opened == o + 1); (void) read(2); CHECK(talk(2, "at+cpin?") == "\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n"); }
        write(1, S(2000, 'x') + "\r"); run(900); CHECK(g.line[1].lost > 0); (void) read(1); gln_line_used(&g, 1, false); gln_line_used(&g, 1, true); CHECK(g.line[1].name == S("call"));
    }
    /* nobody there: called for ever, but not without pauses, and the modem is to be started anew */
    { unsigned again = 0, anew = 0; g = GLn(); now = 100; Modem modem{}; modem.kind = NONE; m = &modem; gln_begin(&g); gln_opened(&g, now); modem.open = false; for (int i = 0; i < 40000; ++i) { gln_step(&g, now); now += 5; g.out.out = g.out.in; if (g.reopen) { g.reopen = false; ++again; gln_opened(&g, now); } if (g.restart) { g.restart = false; ++anew; } } CHECK(!g.alive && again > 12 && anew == again / 2); }
    printf("%u checks, %u failed\n", checks, failed); return failed != 0;
}
