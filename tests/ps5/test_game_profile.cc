// Game settings (game-profile.cc): option stepping, keys, and a game's own settings file
#include "game-profile.hh"
#include "ps5_test.h"
#include "xog_ui.h"

TEST(game_key_uses_title_id)
{
    CHECK_EQ(GameKey(0x4d530004, "halo.iso"), std::string("4D530004"));
    CHECK_EQ(GameKey(0, "halo.iso"), std::string("halo.iso"));
}

TEST(game_option_step_wraps_both_ways)
{
    const int v = GameOptionStep(GO_VOLUME, 10, 1, false);
    CHECK(v != 10);
    CHECK_EQ(GameOptionStep(GO_VOLUME, v, -1, false), 10);
    // a full circle comes back
    int x = 5;
    int n = 0;
    do {
        x = GameOptionStep(GO_VOLUME, x, 1, false);
        n++;
    } while (x != 5 && n < 100);
    CHECK_EQ(x, 5);
}

TEST(game_option_step_with_default_includes_default)
{
    bool seen = false;
    int x = GAME_DEFAULT;
    for (int i = 0; i < 50; i++) {
        x = GameOptionStep(GO_AA, x, 1, true);
        seen |= x == GAME_DEFAULT;
    }
    CHECK(seen);
    CHECK(GameOptionStep(GO_AA, GAME_DEFAULT, 1, true) != GAME_DEFAULT);
}

TEST(game_profile_save_load_round_trip)
{
    Ps5TempDir();
    GameProfile p;
    p.value[GO_ASPECT] = CONFIG_DISPLAY_UI_ASPECT_RATIO_4X3;
    p.value[GO_FIT] = CONFIG_DISPLAY_UI_FIT_STRETCH;
    p.value[GO_VOLUME] = 6;
    GameProfileSave("4D530004", p);
    const GameProfile r = GameProfileLoad("4D530004");
    CHECK_EQ(r.value[GO_ASPECT], (int)CONFIG_DISPLAY_UI_ASPECT_RATIO_4X3);
    CHECK_EQ(r.value[GO_FIT], (int)CONFIG_DISPLAY_UI_FIT_STRETCH);
    CHECK_EQ(r.value[GO_VOLUME], 6);
    CHECK_EQ(r.value[GO_AA], GAME_DEFAULT);
}

TEST(game_profile_unknown_game_is_all_default)
{
    Ps5TempDir();
    const GameProfile r = GameProfileLoad("FFFFFFFF");
    for (int i = 0; i < GO__COUNT; i++) {
        CHECK_EQ(r.value[i], GAME_DEFAULT);
    }
}
