/*
 * hakuX native core — the NAT backend (net=nat): the Internet through a
 * user-mode TCP/IP stack (libslirp, as xemu's NAT), so the console reaches
 * Xbox Live through Insignia with no host privileges.
 *
 * The console's network is 10.0.2.0/24: the gateway is 10.0.2.2 and DHCP
 * leases from 10.0.2.15. The DNS server DHCP gives is the configured one
 * itself (dns=, Insignia's by default), outside that network: the queries
 * leave as any UDP does, so libslirp never looks for the host's resolver
 * (Android has no /etc/resolv.conf) and the console needs no settings. One
 * host socket serves each port the console sends from, whoever it sends to,
 * and takes datagrams from anyone (Xbox Live's peer-to-peer traffic on UDP
 * 3074). The phone's own loopback stays out of reach.
 *
 * Everything runs on the network thread: libslirp's descriptors join its
 * poll (fill/poll), its timers are checked there, and the guest's frames are
 * handed to it there (input).
 */
#include "native/net/net.h"
#include "native/core/nc.h"

#include <libslirp.h>

#include <arpa/inet.h>
#include <poll.h>
#include <pthread.h>
#if defined(__PROSPERO__)
#include <sys/socket.h>                 /* AF_INET: the PS5's <arpa/inet.h> doesn't bring it (as net.c) */
#endif
#include <string.h>
#include <time.h>

#define INSIGNIA_DNS "46.101.64.175"
#define TIMERS 4

typedef struct Timer {
    bool used, armed;
    int64_t expire_ms;
    SlirpTimerId id;
    void *cb_opaque;
} Timer;

static struct {
    Slirp *slirp;
    Timer timer[TIMERS];
    struct pollfd *fds;                 /* this round's, while fill and poll run */
    int nfds, maxfds;
    uint64_t overflow;                  /* descriptors that didn't fit */
} g_nat;

static int64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

/* ------------------------------------------------- libslirp's callbacks */

static slirp_ssize_t cb_send_packet(const void *buf, size_t len, void *opaque)
{
    nc_net_deliver(buf, len);
    return (slirp_ssize_t)len;
}

static void cb_guest_error(const char *msg, void *opaque)
{
    nc_log("hakuX-native-net", "nat: guest error: %s", msg);
}

static int64_t cb_clock_get_ns(void *opaque)
{
    return now_ns();
}

static void *cb_timer_new_opaque(SlirpTimerId id, void *cb_opaque, void *opaque)
{
    for (unsigned i = 0; i < TIMERS; i++) {
        Timer *t = &g_nat.timer[i];
        if (!t->used) {
            *t = (Timer){ .used = true, .id = id, .cb_opaque = cb_opaque };
            return t;
        }
    }
    nc_log("hakuX-native-net", "nat: no timer free");
    return NULL;
}

static void cb_timer_free(void *timer, void *opaque)
{
    if (timer) {
        *(Timer *)timer = (Timer){ 0 };
    }
}

static void cb_timer_mod(void *timer, int64_t expire_ms, void *opaque)
{
    if (timer) {
        ((Timer *)timer)->expire_ms = expire_ms;
        ((Timer *)timer)->armed = true;
    }
}

static void cb_poll_fd(int fd, void *opaque)
{
}

static void cb_notify(void *opaque)
{
    /* nothing to wake: libslirp only ever runs on the network thread */
}

static const SlirpCb g_cb = {
    .send_packet = cb_send_packet,
    .guest_error = cb_guest_error,
    .clock_get_ns = cb_clock_get_ns,
    .timer_free = cb_timer_free,
    .timer_mod = cb_timer_mod,
    .register_poll_fd = cb_poll_fd,
    .unregister_poll_fd = cb_poll_fd,
    .notify = cb_notify,
    .timer_new_opaque = cb_timer_new_opaque,
};

/* ------------------------------------------------------------ backend */

static bool nat_init(void)
{
    const NcNetConfig *c = nc_net_config();
    struct in_addr dns = { .s_addr = c->dns[0] };
    if (!dns.s_addr) {
        inet_pton(AF_INET, INSIGNIA_DNS, &dns);
    }
    SlirpConfig cfg = {
        .version = 4,
        .in_enabled = true,
        .vhostname = "hakuX",
        .vnameserver = dns,
        .disable_host_loopback = true,
        .disable_dns = true,            /* dns is a real server: no redirect */
    };
    inet_pton(AF_INET, "10.0.2.0", &cfg.vnetwork);
    inet_pton(AF_INET, "255.255.255.0", &cfg.vnetmask);
    inet_pton(AF_INET, "10.0.2.2", &cfg.vhost);
    inet_pton(AF_INET, "10.0.2.15", &cfg.vdhcp_start);
    g_nat.slirp = slirp_new(&cfg, &g_cb, NULL);
    if (!g_nat.slirp) {
        nc_log("hakuX-native-net", "nat: libslirp didn't start");
        return false;
    }
    char b[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &dns, b, sizeof(b));
    nc_log("hakuX-native-net", "nat: libslirp %s, 10.0.2.0/24, DNS %s", slirp_version_string(), b);
    return true;
}

/* ------------------------------------------------ names answered here */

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

static bool name_lookup(const char *n, uint32_t *ip)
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

/* A DNS question (IPv4, UDP to port 53, one A question) for a name in the
 * table: its answer, delivered to the console; true when answered. */
static bool answer_name(const uint8_t *f, size_t len)
{
    if (!g_names.n || len < 14 + 20 + 8 + 12 + 5 || f[12] != 0x08 || f[13] != 0x00) {
        return false;
    }
    const uint8_t *ip = f + 14;
    const size_t ihl = (size_t)(ip[0] & 15) * 4;
    if (ip[9] != 17 || ihl < 20 || ((ip[6] << 8 | ip[7]) & 0x3fff) || len < 14 + ihl + 8 + 12 + 5) {
        return false;
    }
    const uint8_t *udp = ip + ihl;
    if ((udp[2] << 8 | udp[3]) != 53) {
        return false;
    }
    const uint8_t *q = udp + 8;
    const size_t qlen = len - 14 - ihl - 8;
    if ((q[2] & 0x80) || (q[4] << 8 | q[5]) != 1) {
        return false;                   /* an answer, or not one question */
    }
    char name[64];
    size_t at = 12, o = 0;
    while (at < qlen && q[at] && q[at] < 64) {
        const unsigned l = q[at++];
        if (at + l > qlen || o + l + 2 > sizeof(name)) {
            return false;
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
        return false;
    }
    const size_t qend = at + 5;         /* past the name's end, its type and class */
    const unsigned qtype = (unsigned)(q[at + 1] << 8 | q[at + 2]);
    uint32_t addr;
    if (!name_lookup(name, &addr)) {
        return false;
    }
    /* A: one record. Another type (AAAA...): no records, no error, as
     * insigniaDNS answers a name it has only an A for. */
    const bool a_rec = qtype == 1;
    uint8_t r[NC_NET_FRAME_MAX];
    const size_t dlen = qend + (a_rec ? 16 : 0);
    if (14 + 20 + 8 + dlen > sizeof(r)) {
        return false;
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
    nc_net_deliver(r, 14 + iplen);
    static unsigned s_logged;
    if (s_logged++ < 16) {
        char b[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &addr, b, sizeof(b));
        nc_log("hakuX-native-net", "nat: %s answered here (Insignia's zones): %s", name, a_rec ? b : "no A asked");
    }
    return true;
}

static void nat_input(const uint8_t *frame, size_t len)
{
    if (answer_name(frame, len)) {
        return;
    }
    slirp_input(g_nat.slirp, frame, (int)len);
}

static int add_poll(int fd, int events, void *opaque)
{
    if (g_nat.nfds >= g_nat.maxfds) {
        g_nat.overflow++;
        return -1;
    }
    struct pollfd *p = &g_nat.fds[g_nat.nfds];
    p->fd = fd;
    p->events = (short)((events & SLIRP_POLL_IN ? POLLIN : 0) | (events & SLIRP_POLL_OUT ? POLLOUT : 0) |
                        (events & SLIRP_POLL_PRI ? POLLPRI : 0));
    p->revents = 0;
    return g_nat.nfds++;
}

static int get_revents(int idx, void *opaque)
{
    if (idx < 0 || idx >= g_nat.nfds) {
        return 0;
    }
    const short r = g_nat.fds[idx].revents;
    return (r & POLLIN ? SLIRP_POLL_IN : 0) | (r & POLLOUT ? SLIRP_POLL_OUT : 0) |
           (r & POLLPRI ? SLIRP_POLL_PRI : 0) | (r & POLLERR ? SLIRP_POLL_ERR : 0) |
           (r & POLLHUP ? SLIRP_POLL_HUP : 0);
}

static int nat_fill(struct pollfd *fds, int max, int *timeout_ms)
{
    g_nat.fds = fds;
    g_nat.maxfds = max;
    g_nat.nfds = 0;
    uint32_t timeout = (uint32_t)*timeout_ms;
    slirp_pollfds_fill(g_nat.slirp, &timeout, add_poll, NULL);
    const int64_t now = now_ns() / 1000000;
    for (unsigned i = 0; i < TIMERS; i++) {
        const Timer *t = &g_nat.timer[i];
        if (t->used && t->armed) {
            const int64_t left = t->expire_ms > now ? t->expire_ms - now : 0;
            timeout = left < timeout ? (uint32_t)left : timeout;
        }
    }
    *timeout_ms = (int)timeout;
    return g_nat.nfds;
}

static void nat_poll(struct pollfd *fds, int n)
{
    g_nat.fds = fds;
    g_nat.nfds = n;
    slirp_pollfds_poll(g_nat.slirp, 0, get_revents, NULL);
    const int64_t now = now_ns() / 1000000;
    for (unsigned i = 0; i < TIMERS; i++) {
        Timer *t = &g_nat.timer[i];
        if (t->used && t->armed && t->expire_ms <= now) {
            t->armed = false;
            slirp_handle_timer(g_nat.slirp, t->id, t->cb_opaque);
        }
    }
    static unsigned s_logged;
    if (g_nat.overflow && s_logged++ < 8) {
        nc_log("hakuX-native-net", "nat: %llu descriptors over the poll's %d", (unsigned long long)g_nat.overflow,
               g_nat.maxfds);
    }
    g_nat.overflow = 0;
}

const NcNetBackend nc_net_nat = {
    .name = "nat",
    .init = nat_init,
    .input = nat_input,
    .fill = nat_fill,
    .poll = nat_poll,
};
