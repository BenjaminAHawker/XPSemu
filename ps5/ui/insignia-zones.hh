// XPSemu: Insignia's DNS zones for the Xbox's NAT network (insignia-zones.cc). GPL-2.0-or-later.
#pragma once
#include <string>

// The zones in json (insignia.live/dns_zones.json's form) given to the NAT backend; "p" entries
// looked up with resolve (none: skipped). Returns how many names it gave.
unsigned InsigniaZonesApply(const std::string &json, std::string (*resolve)(const char *host));

// net=nat: the zones kept from before at once, then fetched again on a thread of their own.
extern "C" void xog_insignia_zones_start(void);
