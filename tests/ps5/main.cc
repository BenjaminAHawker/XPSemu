// Runs every TEST and stands in for what the PS5 UI provides elsewhere (ui_main.cc).
#include <filesystem>
#include <stdlib.h>
#include <unistd.h>

#include "ps5_test.h"
#include "xog_ui.h"

int g_ps5_failures;
std::vector<Ps5Test> &Ps5Tests()
{
    static std::vector<Ps5Test> tests;
    return tests;
}

// ui_main.cc's, here: the settings live in memory, the base path is the test's folder
XogConfig g_cfg;
static std::string g_base = "/tmp/";
int g_settings_saves;
void xemu_settings_save(void) { g_settings_saves++; }
const char *xemu_settings_get_base_path(void) { return g_base.c_str(); }

std::string Ps5TempDir()
{
    char tmpl[] = "/tmp/xpsemu-test-XXXXXX";
    const char *d = mkdtemp(tmpl);
    g_base = std::string(d ? d : "/tmp") + "/";
    return g_base;
}

int main(int argc, char **argv)
{
    int run = 0, failed = 0;
    for (const Ps5Test &t : Ps5Tests()) {
        if (argc > 1 && std::string(argv[1]) != t.name) {
            continue;
        }
        const int before = g_ps5_failures;
        g_cfg = XogConfig();
        t.fn();
        run++;
        const bool ok = g_ps5_failures == before;
        failed += !ok;
        printf("%s %s\n", ok ? "PASS" : "FAIL", t.name);
    }
    printf("%d tests, %d failed\n", run, failed);
    return failed || run == 0 ? 1 : 0;
}
