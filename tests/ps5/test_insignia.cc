// Insignia's DNS zones (ps5/ui/insignia-zones.cc) and the NAT's own DNS answers (core/native/net/names.c).
#include <arpa/inet.h>
#include <stdarg.h>
#include <string.h>

#include "insignia-zones.hh"
#include "ps5_test.h"

// sizes, counts and addresses are unsigned: compared as long long, which the harness prints
#define CHECK_EQ_N(a, b) CHECK_EQ((long long)(a), (long long)(b))

extern "C" {
#include "native/net/net.h"
void nc_log(const char *, const char *, ...) {}
}

// cover-download.cc's, which the zones' fetch thread uses (never started here)
bool CoverHttpGet(const std::string &, std::string *) { return false; }
std::string CoverResolve(const char *) { return ""; }

static uint32_t Ip(const char *text)
{
    in_addr a{};
    inet_pton(AF_INET, text, &a);
    return a.s_addr;
}

static uint32_t Lookup(const char *name)
{
    uint32_t ip = 0;
    return nc_nat_lookup(name, &ip) ? ip : 0;
}

static std::string ResolveStub(const char *host)
{
    return std::string(host) == "relay.example.net" ? "198.51.100.7" : "";
}

TEST(insignia_zones_give_a_records_and_skip_junk)
{
    const std::string json = R"([
        {"name": "zones-a.xboxlive.com", "type": "a", "value": "203.0.113.10"},
        {"name": "ZONES-B.XboxLive.com.", "type": "a", "value": "203.0.113.11"},
        {"name": "zones-c.xboxlive.com", "type": "p", "value": "relay.example.net"},
        {"name": "zones-d.xboxlive.com", "type": "cname", "value": "203.0.113.12"},
        {"name": "zones-e.xboxlive.com", "type": "a", "value": "not an address"},
        {"type": "a", "value": "203.0.113.13"}
    ])";
    CHECK_EQ_N(InsigniaZonesApply(json, ResolveStub), 3u);
    CHECK_EQ_N(Lookup("zones-a.xboxlive.com"), Ip("203.0.113.10"));
    CHECK_EQ_N(Lookup("zones-b.xboxlive.com"), Ip("203.0.113.11"));   // case and the final dot ignored
    CHECK_EQ_N(Lookup("zones-c.xboxlive.com"), Ip("198.51.100.7"));   // "p": the host's address
    CHECK_EQ_N(Lookup("zones-d.xboxlive.com"), 0u);
    CHECK_EQ_N(Lookup("zones-e.xboxlive.com"), 0u);
}

TEST(insignia_zones_skip_p_entries_without_a_resolver)
{
    const std::string json = R"([{"name": "zones-p.xboxlive.com", "type": "p", "value": "relay.example.net"}])";
    CHECK_EQ_N(InsigniaZonesApply(json, nullptr), 0u);
    CHECK_EQ_N(Lookup("zones-p.xboxlive.com"), 0u);
}

TEST(insignia_zones_name_again_replaces_its_address)
{
    nc_nat_set_name("zones-r.xboxlive.com", Ip("203.0.113.20"));
    const unsigned before = nc_nat_names();
    nc_nat_set_name("Zones-R.xboxlive.com", Ip("203.0.113.21"));
    CHECK_EQ_N(nc_nat_names(), before);
    CHECK_EQ_N(Lookup("zones-r.xboxlive.com"), Ip("203.0.113.21"));
}

// A console's DNS question as an Ethernet frame: 10.0.2.15:1030 -> server:port, one question.
static std::vector<uint8_t> Question(const char *name, uint16_t qtype, uint16_t port = 53, bool response = false)
{
    std::vector<uint8_t> dns = { 0x12, 0x34, (uint8_t)(response ? 0x81 : 0x01), 0x00, 0, 1, 0, 0, 0, 0, 0, 0 };
    for (const char *p = name; *p;) {
        const char *dot = strchr(p, '.');
        const size_t l = dot ? (size_t)(dot - p) : strlen(p);
        dns.push_back((uint8_t)l);
        dns.insert(dns.end(), p, p + l);
        p += l + (dot ? 1 : 0);
    }
    dns.insert(dns.end(), { 0, (uint8_t)(qtype >> 8), (uint8_t)qtype, 0, 1 });
    std::vector<uint8_t> f = { 0x52, 0x55, 0x0a, 0x00, 0x02, 0x02,     // to the gateway
                               0x00, 0x50, 0xf2, 0x80, 0x5c, 0xbe,     // from the console
                               0x08, 0x00 };
    const size_t iplen = 20 + 8 + dns.size();
    const uint8_t ip[20] = { 0x45, 0, (uint8_t)(iplen >> 8), (uint8_t)iplen, 0, 1, 0, 0, 64, 17, 0, 0,
                             10, 0, 2, 15, 46, 101, 64, 175 };
    f.insert(f.end(), ip, ip + 20);
    const size_t ulen = 8 + dns.size();
    f.insert(f.end(), { 0x04, 0x06, (uint8_t)(port >> 8), (uint8_t)port, (uint8_t)(ulen >> 8), (uint8_t)ulen, 0, 0 });
    f.insert(f.end(), dns.begin(), dns.end());
    return f;
}

static bool ChecksumOk(const uint8_t *ip)
{
    uint32_t sum = 0;
    for (int i = 0; i < 20; i += 2) {
        sum += (uint32_t)(ip[i] << 8 | ip[i + 1]);
    }
    while (sum >> 16) {
        sum = (sum & 0xffff) + (sum >> 16);
    }
    return sum == 0xffff;
}

TEST(nat_answers_an_a_question_for_a_zone_name)
{
    nc_nat_set_name("macs-test.xboxlive.com", Ip("203.0.113.30"));
    const std::vector<uint8_t> q = Question("MACS-TEST.XboxLive.com", 1);
    uint8_t r[1536];
    uint32_t given = 0;
    const size_t n = nc_nat_dns_answer(q.data(), q.size(), r, sizeof(r), &given);
    CHECK_EQ_N(n, q.size() + 16);                     // the question, plus one A record
    CHECK_EQ_N(given, Ip("203.0.113.30"));
    CHECK(!memcmp(r, q.data() + 6, 6) && !memcmp(r + 6, q.data(), 6));     // MACs swapped
    const uint8_t *ip = r + 14, *udp = ip + 20, *dns = udp + 8;
    CHECK(ChecksumOk(ip));
    CHECK(!memcmp(ip + 12, q.data() + 14 + 16, 4));  // from the server the console asked
    CHECK(!memcmp(ip + 16, q.data() + 14 + 12, 4));
    CHECK_EQ_N((int)(udp[0] << 8 | udp[1]), 53);
    CHECK_EQ_N((int)(udp[2] << 8 | udp[3]), 1030);
    CHECK_EQ_N((int)(dns[0] << 8 | dns[1]), 0x1234);   // the question's ID
    CHECK((dns[2] & 0x80) && (dns[3] & 0x0f) == 0); // an answer, no error
    CHECK_EQ_N((int)(dns[6] << 8 | dns[7]), 1);
    uint32_t addr;
    memcpy(&addr, r + n - 4, 4);
    CHECK_EQ_N(addr, Ip("203.0.113.30"));
}

TEST(nat_answers_another_type_for_a_zone_name_with_no_records)
{
    nc_nat_set_name("aaaa-test.xboxlive.com", Ip("203.0.113.31"));
    const std::vector<uint8_t> q = Question("aaaa-test.xboxlive.com", 28);
    uint8_t r[1536];
    uint32_t given = 1;
    const size_t n = nc_nat_dns_answer(q.data(), q.size(), r, sizeof(r), &given);
    CHECK_EQ_N(n, q.size());
    CHECK_EQ_N(given, 0u);
    const uint8_t *dns = r + 14 + 20 + 8;
    CHECK((dns[2] & 0x80) && (dns[3] & 0x0f) == 0);
    CHECK_EQ_N((int)(dns[6] << 8 | dns[7]), 0);
}

TEST(nat_leaves_other_frames_to_the_dns_server)
{
    nc_nat_set_name("left-test.xboxlive.com", Ip("203.0.113.32"));
    uint8_t r[1536];
    uint32_t given;
    std::vector<uint8_t> q = Question("not-in-zones.example.com", 1);
    CHECK_EQ_N(nc_nat_dns_answer(q.data(), q.size(), r, sizeof(r), &given), 0u);
    q = Question("left-test.xboxlive.com", 1, 5353);        // not port 53
    CHECK_EQ_N(nc_nat_dns_answer(q.data(), q.size(), r, sizeof(r), &given), 0u);
    q = Question("left-test.xboxlive.com", 1, 53, true);    // a response, not a question
    CHECK_EQ_N(nc_nat_dns_answer(q.data(), q.size(), r, sizeof(r), &given), 0u);
    q = Question("left-test.xboxlive.com", 1);
    CHECK_EQ_N(nc_nat_dns_answer(q.data(), q.size(), r, 40, &given), 0u);     // no room
    CHECK_EQ_N(nc_nat_dns_answer(q.data(), 20, r, sizeof(r), &given), 0u);    // cut short
}
