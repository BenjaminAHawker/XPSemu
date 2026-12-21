// The Xbox dashboard's start lines (dashboard-start.cc), as main_ps5.c reads them
#include "ps5_test.h"
#include "xog_ui.h"

static bool Has(const std::string &lines, const std::string &line)
{
    return ("\n" + lines).find("\n" + line + "\n") != std::string::npos;
}

TEST(dash_start_default_settings_exact)
{
    // The whole start with default settings: any change here changes what the dashboard boots with.
    const XogConfig c;
    CHECK_EQ(XogDashboardStartLines(c, 1),
             std::string("none\ndash\nkey=dashboard\nname=Xbox Dashboard\nscale=4\nupscale=sgsr\naf=16\n"
                         "cas=4\ntexsharp=0\ncrt=0\nvolume=10\nfps=1\navpack=hdtv\nlang=1\nvideo=80000\n"));
}

TEST(dash_start_auto_sends_no_aspect)
{
    XogConfig c;
    c.dashboard_aspect = CONFIG_DASH_ASPECT_AUTO;
    CHECK(XogDashboardStartLines(c, 1).find("aspect=") == std::string::npos);
}

TEST(dash_start_aspect_lines_match_the_parser)
{
    // main_ps5.c accepts exactly "4:3", "16:9" and "stretch" (anything else is Auto)
    XogConfig c;
    c.dashboard_aspect = CONFIG_DASH_ASPECT_4X3;
    CHECK(Has(XogDashboardStartLines(c, 1), "aspect=4:3"));
    c.dashboard_aspect = CONFIG_DASH_ASPECT_16X9;
    CHECK(Has(XogDashboardStartLines(c, 1), "aspect=16:9"));
    c.dashboard_aspect = CONFIG_DASH_ASPECT_STRETCH;
    CHECK(Has(XogDashboardStartLines(c, 1), "aspect=stretch"));
    c.dashboard_aspect = 99;
    CHECK(XogDashboardStartLines(c, 1).find("aspect=") == std::string::npos);
}

TEST(dash_start_follows_settings)
{
    XogConfig c;
    c.scale = 2;
    c.upscale = CONFIG_UPSCALE_CAS;
    c.fastforward = true;
    c.avpack = CONFIG_SYS_AVPACK_SCART;
    const std::string l = XogDashboardStartLines(c, 5);
    CHECK(Has(l, "scale=2"));
    CHECK(Has(l, "upscale=cas"));
    CHECK(Has(l, "ff=1"));
    CHECK(Has(l, "avpack=scart"));
    CHECK(Has(l, "lang=5"));
    c.avpack = 42;          // out of range: clamped to the last (RF, sent as "standard")
    CHECK(Has(XogDashboardStartLines(c, 1), "avpack=standard"));
}

TEST(net_start_off_sends_nothing)
{
    XogConfig c;    // Off by default: the dashboard's start is as before
    CHECK(XogNetStartLines(c).empty());
    c.net = 99;
    CHECK(XogNetStartLines(c).empty());
}

TEST(net_start_lines_match_the_core)
{
    // core/native/net/net.c takes net=off|nat|lan|kai and dns=A.B.C.D[,A.B.C.D]
    XogConfig c;
    c.net = CONFIG_NET_INSIGNIA;
    CHECK_EQ(XogNetStartLines(c), std::string("net=nat\n"));
    c.net_dns = "192.168.1.50";
    CHECK_EQ(XogNetStartLines(c), std::string("net=nat\ndns=192.168.1.50\n"));
    c.net = CONFIG_NET_LAN;
    CHECK_EQ(XogNetStartLines(c), std::string("net=lan\n"));
}

TEST(net_start_dns_cannot_add_lines)
{
    XogConfig c;
    c.net = CONFIG_NET_INSIGNIA;
    c.net_dns = "1.2.3.4\nnodash\r ,5.6.7.8";
    CHECK_EQ(XogNetStartLines(c), std::string("net=nat\ndns=1.2.3.4,5.6.7.8\n"));
    c.net_dns = "\n";
    CHECK_EQ(XogNetStartLines(c), std::string("net=nat\n"));
}

TEST(dash_start_carries_the_network)
{
    XogConfig c;
    c.net = CONFIG_NET_INSIGNIA;
    CHECK(Has(XogDashboardStartLines(c, 1), "net=nat"));
}
