/*
 * hakuX native core: names the network answers itself (Insignia's DNS zones).
 *
 * A network that answers port 53 itself (a router, an ISP) sends the
 * console's sign-in names to Microsoft's old servers. The NAT backend
 * (nat.c) answers the names in this table first, as insigniaDNS does:
 * ps5/ui/insignia-zones.cc fills it from insignia.live/dns_zones.json.
 * No libslirp here, so the host tests build it (tests/ps5).
 */

#include "native/net/net.h"

#include <pthread.h>
#include <string.h>

#define NAMES 128

static struct {
    pthread_mutex_t lock;
    unsigned n;
    char name[NAMES][64];
    uint32_t ip[NAMES];
} g_names = { .lock = PTHREAD_MUTEX_INITIALIZER };

static void name_norm(char *out, size_t cap, const char *in)
{
    size_t o = 0;
    for (; *in && o + 1 < cap; in++) {
        out[o++] = *in >= 'A' && *in <= 'Z' ? (char)(*in - 'A' + 'a') : *in;
    }
    if (o && out[o - 1] == '.') {
        o--;
    }
    out[o] = 0;
}

void nc_nat_set_name(const char *name, uint32_t ip)
{
    char n[64];
    name_norm(n, sizeof(n), name);
    if (!n[0]) {
        return;
    }
    pthread_mutex_lock(&g_names.lock);
    unsigned i = 0;
    while (i < g_names.n && strcmp(g_names.name[i], n)) {
        i++;
    }
    if (i < NAMES) {
        memcpy(g_names.name[i], n, sizeof(n));
        g_names.ip[i] = ip;
        g_names.n += i == g_names.n;
    }
    pthread_mutex_unlock(&g_names.lock);
}

unsigned nc_nat_names(void)
{
    pthread_mutex_lock(&g_names.lock);
    const unsigned n = g_names.n;
    pthread_mutex_unlock(&g_names.lock);
    return n;
}

bool nc_nat_lookup(const char *n, uint32_t *ip)
{
    bool found = false;
    pthread_mutex_lock(&g_names.lock);
    for (unsigned i = 0; i < g_names.n && !found; i++) {
        if (!strcmp(g_names.name[i], n)) {
            *ip = g_names.ip[i];
            found = true;
        }
    }
    pthread_mutex_unlock(&g_names.lock);
    return found;
}

static uint16_t ip_checksum(const uint8_t *p, size_t n)
{
    uint32_t sum = 0;
    for (size_t i = 0; i + 1 < n; i += 2) {
        sum += (uint32_t)(p[i] << 8 | p[i + 1]);
    }
    while (sum >> 16) {
        sum = (sum & 0xffff) + (sum >> 16);
    }
    return (uint16_t)~sum;
}

size_t nc_nat_dns_answer(const uint8_t *f, size_t len, uint8_t *r, size_t cap, uint32_t *answered)
{
    if (!nc_nat_names() || len < 14 + 20 + 8 + 12 + 5 || f[12] != 0x08 || f[13] != 0x00) {
        return 0;
    }
    const uint8_t *ip = f + 14;
    const size_t ihl = (size_t)(ip[0] & 15) * 4;
    if (ip[9] != 17 || ihl < 20 || ((ip[6] << 8 | ip[7]) & 0x3fff) || len < 14 + ihl + 8 + 12 + 5) {
        return 0;
    }
    const uint8_t *udp = ip + ihl;
    if ((udp[2] << 8 | udp[3]) != 53) {
        return 0;
    }
    const uint8_t *q = udp + 8;
    const size_t qlen = len - 14 - ihl - 8;
    if ((q[2] & 0x80) || (q[4] << 8 | q[5]) != 1) {
        return 0;                   /* an answer, or not one question */
    }
    char name[64];
    size_t at = 12, o = 0;
    while (at < qlen && q[at] && q[at] < 64) {
        const unsigned l = q[at++];
        if (at + l > qlen || o + l + 2 > sizeof(name)) {
            return 0;
        }
        if (o) {
            name[o++] = '.';
        }
        for (unsigned i = 0; i < l; i++) {
            const char c = (char)q[at + i];
            name[o++] = c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
        }
        at += l;
    }
    name[o] = 0;
    if (at + 5 > qlen || q[at] != 0) {
        return 0;
    }
    const size_t qend = at + 5;         /* past the name's end, its type and class */
    const unsigned qtype = (unsigned)(q[at + 1] << 8 | q[at + 2]);
    uint32_t addr;
    if (!nc_nat_lookup(name, &addr)) {
        return 0;
    }
    /* A: one record. Another type (AAAA...): no records, no error, as
     * insigniaDNS answers a name it has only an A for. */
    const bool a_rec = qtype == 1;
    const size_t dlen = qend + (a_rec ? 16 : 0);
    if (14 + 20 + 8 + dlen > cap) {
        return 0;
    }
    memcpy(r, f + 6, 6);                /* to the console's MAC, from the one it sent to */
    memcpy(r + 6, f, 6);
    r[12] = 0x08;
    r[13] = 0x00;
    uint8_t *rip = r + 14, *rudp = rip + 20, *rd = rudp + 8;
    memcpy(rd, q, qend);
    rd[2] = 0x84 | (q[2] & 0x01);       /* an answer, authoritative, recursion desired as asked */
    rd[3] = 0x80;                       /* recursion available, no error */
    rd[6] = 0;
    rd[7] = a_rec ? 1 : 0;
    rd[8] = rd[9] = rd[10] = rd[11] = 0;
    if (a_rec) {
        static const uint8_t rr[12] = { 0xc0, 0x0c, 0, 1, 0, 1, 0, 0, 1, 0x2c, 0, 4 };   /* 300 s */
        memcpy(rd + qend, rr, sizeof(rr));
        memcpy(rd + qend + 12, &addr, 4);
    }
    const size_t ulen = 8 + dlen, iplen = 20 + ulen;
    memset(rip, 0, 20);
    rip[0] = 0x45;
    rip[2] = (uint8_t)(iplen >> 8);
    rip[3] = (uint8_t)iplen;
    rip[8] = 64;
    rip[9] = 17;
    memcpy(rip + 12, ip + 16, 4);       /* from the server it asked */
    memcpy(rip + 16, ip + 12, 4);
    const uint16_t ck = ip_checksum(rip, 20);
    rip[10] = (uint8_t)(ck >> 8);
    rip[11] = (uint8_t)ck;
    rudp[0] = udp[2];                   /* from port 53, to the console's */
    rudp[1] = udp[3];
    rudp[2] = udp[0];
    rudp[3] = udp[1];
    rudp[4] = (uint8_t)(ulen >> 8);
    rudp[5] = (uint8_t)ulen;
    rudp[6] = rudp[7] = 0;              /* no checksum (IPv4 allows it) */
    *answered = a_rec ? addr : 0;
    return 14 + iplen;
}
