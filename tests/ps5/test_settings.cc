// settings.txt: XogSettingsWrite / XogSettingsRead (settings.cc)
#include <sstream>

#include "ps5_test.h"
#include "xog_ui.h"

static XogConfig Read(const std::string &text)
{
    std::istringstream in(text);
    XogConfig c;
    XogSettingsRead(in, c);
    return c;
}

static std::string Write(const XogConfig &c)
{
    std::ostringstream out;
    XogSettingsWrite(out, c);
    return out.str();
}

TEST(settings_round_trip_keeps_every_value)
{
    XogConfig c;
    c.scale = 7;
    c.aspect = CONFIG_DISPLAY_UI_ASPECT_RATIO_16X9;
    c.fit = CONFIG_DISPLAY_UI_FIT_STRETCH;
    c.upscale = CONFIG_UPSCALE_CAS;
    c.aa = 2;
    c.af = 8;
    c.cas = 1;
    c.texsharp = 3;
    c.crt = 2;
    c.ssao = 1;
    c.fps_cap = 30;
    c.volume = 3;
    c.fps = CONFIG_FPS_FULL;
    c.avpack = CONFIG_SYS_AVPACK_VGA;
    c.language = 2;
    c.pal60 = false;
    c.notifications = false;
    c.autopatch_widescreen = false;
    c.autopatch_60fps = false;
    c.sounds = c.music = c.covers = c.boot_logo = false;
    c.vibration = c.triggers = false;
    c.fastforward = true;
    c.sides = true;
    c.sides_style = 2;
    c.dashboard_aspect = CONFIG_DASH_ASPECT_STRETCH;

    const XogConfig r = Read(Write(c));
    CHECK_EQ(r.scale, 7);
    CHECK_EQ(r.aspect, (int)CONFIG_DISPLAY_UI_ASPECT_RATIO_16X9);
    CHECK_EQ(r.fit, (int)CONFIG_DISPLAY_UI_FIT_STRETCH);
    CHECK_EQ(r.upscale, (int)CONFIG_UPSCALE_CAS);
    CHECK_EQ(r.aa, 2);
    CHECK_EQ(r.af, 8);
    CHECK_EQ(r.cas, 1);
    CHECK_EQ(r.texsharp, 3);
    CHECK_EQ(r.crt, 2);
    CHECK_EQ(r.ssao, 1);
    CHECK_EQ(r.fps_cap, 30);
    CHECK_EQ(r.volume, 3);
    CHECK_EQ(r.fps, (int)CONFIG_FPS_FULL);
    CHECK_EQ(r.avpack, (int)CONFIG_SYS_AVPACK_VGA);
    CHECK_EQ(r.language, 2);
    CHECK(!r.pal60 && !r.notifications && !r.autopatch_widescreen && !r.autopatch_60fps);
    CHECK(!r.sounds && !r.music && !r.covers && !r.boot_logo && !r.vibration && !r.triggers);
    CHECK(r.fastforward && r.sides);
    CHECK_EQ(r.sides_style, 2);
    CHECK_EQ(r.dashboard_aspect, (int)CONFIG_DASH_ASPECT_STRETCH);
}

TEST(settings_dashboard_aspect_all_values_round_trip)
{
    for (int v = 0; v < CONFIG_DASH_ASPECT__COUNT; v++) {
        XogConfig c;
        c.dashboard_aspect = v;
        CHECK_EQ(Read(Write(c)).dashboard_aspect, v);
    }
}

TEST(settings_dashboard_aspect_bad_values_are_auto)
{
    for (const char *v : { "99", "-1", "4", "abc", "" }) {
        XogConfig c = Read(std::string("scale_chosen=1\ndashboard_aspect=") + v + "\n");
        CHECK_EQ(c.dashboard_aspect, (int)CONFIG_DASH_ASPECT_AUTO);
    }
}

TEST(settings_missing_file_gives_defaults)
{
    const XogConfig d;
    const XogConfig c = Read("");
    CHECK_EQ(c.scale, 4);
    CHECK_EQ(c.aa, 4);
    CHECK_EQ(c.language, 0);
    CHECK_EQ(c.dashboard_aspect, (int)CONFIG_DASH_ASPECT_AUTO);
    CHECK_EQ(c.volume, d.volume);
}

TEST(settings_old_file_without_new_keys)
{
    // a file from before dashboard_aspect (and before the one-time defaults): those take their defaults
    const XogConfig c = Read("scale=2\nvolume=5\nlanguage=3\naa=1\n");
    CHECK_EQ(c.volume, 5);
    CHECK_EQ(c.scale, 4);       // scale_chosen missing: x2 becomes the default once
    CHECK_EQ(c.language, 0);    // language_auto_offered missing: Auto once
    CHECK_EQ(c.aa, 4);          // aa_default_offered missing: SSAA + SMAA once
    CHECK_EQ(c.dashboard_aspect, (int)CONFIG_DASH_ASPECT_AUTO);
}

TEST(settings_clamps_out_of_range)
{
    const XogConfig c =
        Read("scale_chosen=1\nlanguage_auto_offered=1\naa_default_offered=1\nscale=99\nvolume=-3\naa=9\naf=5\ncrt=7\n");
    CHECK_EQ(c.scale, 10);
    CHECK_EQ(c.volume, 0);
    CHECK_EQ(c.aa, 4);
    CHECK_EQ(c.af, 4);      // rounded down to 2, 4, 8 or 16
    CHECK_EQ(c.crt, 2);
}

TEST(settings_ignores_junk_lines)
{
    const XogConfig c = Read("no equals sign\nunknown_key=5\n\nscale_chosen=1\nscale=3\n");
    CHECK_EQ(c.scale, 3);
}

TEST(settings_network_round_trips)
{
    for (int v = 0; v < CONFIG_NET__COUNT; v++) {
        XogConfig c;
        c.net = v;
        c.net_dns = v == CONFIG_NET_INSIGNIA ? "192.168.1.50,46.101.64.175" : "";
        const XogConfig r = Read(Write(c));
        CHECK_EQ(r.net, v);
        CHECK(r.net_dns == c.net_dns);
    }
}

TEST(settings_network_defaults_off_and_bad_values_are_off)
{
    CHECK_EQ(Read("scale_chosen=1\n").net, (int)CONFIG_NET_OFF);
    for (const char *v : {"-1", "3", "99", "nat"}) {
        CHECK_EQ(Read(std::string("scale_chosen=1\nnet=") + v + "\n").net, (int)CONFIG_NET_OFF);
    }
}
