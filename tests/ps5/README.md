# Host unit tests for the PS5 layer

```bash
make -C tests/ps5            # build and run every test (Linux or macOS, C++20)
./tests/ps5/build/ps5-tests settings_ignores_junk_lines   # one test by name
make -C tests/ps5 clean
```

They compile the real XPSemu sources on your computer, with no PS5 toolchain:

| Source | What's tested |
|---|---|
| `ps5/ui/settings.cc` | `settings.txt` written and read: round trips, bad and missing values, old files |
| `ps5/ui/dashboard-start.cc` | The Xbox dashboard's start lines, including `aspect=` as `main_ps5.c` parses it |
| `ps5/ui/game-profile.cc` (+ `ps5/src/padmap_ps5.c`) | Option stepping, game keys, a game's own settings file (in a temp folder) |
| `ps5/ui/insignia-zones.cc` + `core/native/net/names.c` | Insignia's DNS zones parsed into the NAT's name table, and the DNS answer frames the NAT sends back |

`main.cc` stands in for what `ui_main.cc` provides on the console (`g_cfg`, the base path).
Rendering, PS5 system calls and anything on screen still need the console (see the PR's test steps).

To add a test: write `TEST(name) { CHECK(...); CHECK_EQ(a, b); }` in a `test_*.cc`, and list the file in `TESTS` in the Makefile.
