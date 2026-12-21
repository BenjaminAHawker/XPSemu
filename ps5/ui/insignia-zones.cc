// XPSemu: Insignia's DNS zones for the Xbox's NAT network (net=nat). GPL-2.0-or-later.
//
// The console asks Insignia's DNS server where Xbox Live's sign-in servers are. A network that
// answers port 53 itself (a router, an ISP; UDP and TCP alike) sends it to Microsoft's old
// Xbox 360 servers instead, which refuse it (KRB-ERROR 12: the dashboard's "Xbox Live not
// found"). insigniaDNS, Insignia's own answer to that, serves the zones Insignia publishes over
// HTTPS (insignia.live/dns_zones.json): a list of {"name", "type", "value"}, type "a" an
// address, "p" a host whose address it takes. These are the same, given to the NAT backend
// (core/native/net/nat.c), which answers those names itself. The last zones fetched are kept in
// /data/xpsemu/insignia-dns.json and used at once at the next start, then fetched again.
#include <pthread.h>
#include <stdio.h>
#include <string>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "cover-download.hh"
#include "insignia-zones.hh"

extern "C" {
#include "native/net/net.h"
void nc_log(const char *tag, const char *fmt, ...);
}

static const char kZonesUrl[] = "https://insignia.live/dns_zones.json";
static const char kZonesCache[] = "/data/xpsemu/insignia-dns.json";

// A JSON string's value for key inside obj ("" none); escapes kept as they are (names and
// addresses have none).
static std::string Field(const std::string &obj, const char *key)
{
    const std::string k = std::string("\"") + key + "\"";
    size_t at = obj.find(k);
    if (at == std::string::npos) {
        return "";
    }
    at = obj.find(':', at + k.size());
    if (at == std::string::npos) {
        return "";
    }
    at = obj.find('"', at + 1);
    if (at == std::string::npos) {
        return "";
    }
    const size_t end = obj.find('"', at + 1);
    return end == std::string::npos ? "" : obj.substr(at + 1, end - at - 1);
}

unsigned InsigniaZonesApply(const std::string &json, std::string (*resolve)(const char *host))
{
    unsigned n = 0;
    size_t at = 0;
    while ((at = json.find('{', at)) != std::string::npos) {
        const size_t end = json.find('}', at);
        if (end == std::string::npos) {
            break;
        }
        const std::string obj = json.substr(at, end - at + 1);
        at = end + 1;
        const std::string name = Field(obj, "name"), type = Field(obj, "type");
        std::string value = Field(obj, "value");
        if (name.empty() || value.empty()) {
            continue;
        }
        if (type == "p") {
            value = resolve ? resolve(value.c_str()) : "";
        } else if (type != "a") {
            continue;
        }
        struct in_addr a;
        if (value.empty() || inet_pton(AF_INET, value.c_str(), &a) != 1) {
            continue;
        }
        nc_nat_set_name(name.c_str(), a.s_addr);
        n++;
    }
    return n;
}

static bool ReadFile(const char *path, std::string *out)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        return false;
    }
    char buf[4096];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), f)) > 0) {
        out->append(buf, got);
    }
    fclose(f);
    return !out->empty();
}

static void *Fetch(void *)
{
    std::string body;
    if (!CoverHttpGet(kZonesUrl, &body) || body.empty()) {
        nc_log("xog-net", "Insignia's DNS zones: couldn't fetch %s (%u names from before)", kZonesUrl, nc_nat_names());
        return nullptr;
    }
    const unsigned n = InsigniaZonesApply(body, CoverResolve);
    nc_log("xog-net", "Insignia's DNS zones: %u names from %s (%zu bytes)", n, kZonesUrl, body.size());
    if (n) {
        const std::string tmp = std::string(kZonesCache) + ".new";
        FILE *f = fopen(tmp.c_str(), "wb");
        if (f) {
            const bool ok = fwrite(body.data(), 1, body.size(), f) == body.size();
            if (fclose(f) == 0 && ok) {
                rename(tmp.c_str(), kZonesCache);
            }
        }
    }
    return nullptr;
}

extern "C" void xog_insignia_zones_start(void)
{
    std::string cached;
    if (ReadFile(kZonesCache, &cached)) {
        // "p" entries wait for the fetch: no lookups on the boot's path
        const unsigned n = InsigniaZonesApply(cached, nullptr);
        nc_log("xog-net", "Insignia's DNS zones: %u names from %s", n, kZonesCache);
    }
    pthread_t t;
    if (pthread_create(&t, nullptr, Fetch, nullptr) == 0) {
        pthread_detach(t);
    }
}
