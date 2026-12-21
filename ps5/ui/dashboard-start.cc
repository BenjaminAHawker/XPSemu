// XOG: the Xbox dashboard's start (System > Xbox Dashboard), line by line, as main_ps5.c reads it.
// Out of dashboard.cc so it can be checked on a computer (tests/ps5). GPL-3.0-or-later.
#include <algorithm>
#include <stdio.h>
#include <string>

#include "xog_ui.h"

std::string XogDashboardStartLines(const XogConfig &c, int language)
{
    static const char *const kAvpack[] = { "hdtv", "standard", "svideo", "scart", "vga", "standard" };
    char video[32];
    snprintf(video, sizeof(video), "video=%x", 0x80000u);
    std::string lines = "none\ndash\nkey=dashboard\nname=Xbox Dashboard\n";
    lines += "scale=" + std::to_string(c.scale) + "\n";
    lines += c.upscale == CONFIG_UPSCALE_SHARP ? "upscale=sgsr\n" :
             c.upscale == CONFIG_UPSCALE_CAS ? "upscale=cas\n" : "upscale=bilinear\n";
    lines += "af=" + std::to_string(c.af) + "\n";
    if (c.fastforward) {
        lines += "ff=1\n";    // patch 253
    }
    lines += "cas=" + std::to_string(c.cas) + "\ntexsharp=" + std::string("0") +
             "\ncrt=" + std::to_string(c.crt) + "\n";     // patch 247
    lines += "volume=" + std::to_string(c.volume) + "\n";
    lines += "fps=" + std::to_string(c.fps) + "\n";
    lines += std::string("avpack=") + kAvpack[std::clamp(c.avpack, 0, 5)] + "\n";
    lines += "lang=" + std::to_string(language) + "\n";
    lines += std::string(video) + "\n";
    switch (c.dashboard_aspect) {   // set in its quick menu (touchpad); Auto: no line, the start is as it was
    case CONFIG_DASH_ASPECT_4X3: lines += "aspect=4:3\n"; break;
    case CONFIG_DASH_ASPECT_16X9: lines += "aspect=16:9\n"; break;
    case CONFIG_DASH_ASPECT_STRETCH: lines += "aspect=stretch\n"; break;
    default: break;
    }
    lines += XogNetStartLines(c);
    return lines;
}

std::string XogNetStartLines(const XogConfig &c)
{
    switch (c.net) {
    case CONFIG_NET_INSIGNIA: {
        // The core's NAT gives the Xbox Insignia's DNS by itself; dns= only for your own (an ISP that blocks
        // Insignia's, a local insigniaDNS). Only an address list's characters reach the start file.
        std::string dns;
        for (char ch : c.net_dns) {
            if ((ch >= '0' && ch <= '9') || ch == '.' || ch == ',') {
                dns += ch;
            }
        }
        return dns.empty() ? "net=nat\n" : "net=nat\ndns=" + dns + "\n";
    }
    case CONFIG_NET_LAN: return "net=lan\n";
    default: return "";     // no line: the core's default, no network (cable out)
    }
}
