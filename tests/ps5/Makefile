# Host unit tests for XPSemu's PS5 layer: `make -C tests/ps5` (Linux or macOS, any C++20 compiler).
# They build the real sources below on this computer; nothing PS5-specific is needed.
ROOT := ../..
CXX ?= c++
CC ?= cc
CXXFLAGS ?= -std=gnu++20 -O1 -g -Wall -Wno-unused-function
CFLAGS ?= -std=gnu11 -O1 -g -w
INCLUDES := -I$(ROOT)/ps5/ui -I$(ROOT)/ps5/src -I$(ROOT)/ps5/include -I$(ROOT)/ui/thirdparty/stb_image \
            -I$(ROOT)/ui/thirdparty/fpng -I$(ROOT)/ui/thirdparty/fa -I$(ROOT)/third_party/imgui
OUT := build

# SANITIZE=1: the same tests with AddressSanitizer and UBSan, in their own folder. The first error fails the run.
ifeq ($(SANITIZE),1)
OUT := build/sanitize
SANFLAGS := -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
endif

SOURCES := $(ROOT)/ps5/ui/settings.cc $(ROOT)/ps5/ui/dashboard-start.cc $(ROOT)/ps5/ui/game-profile.cc
C_SOURCES := $(ROOT)/ps5/src/padmap_ps5.c
TESTS := main.cc test_settings.cc test_dashboard_start.cc test_game_profile.cc

OBJS := $(patsubst %,$(OUT)/%.o,$(notdir $(SOURCES) $(C_SOURCES) $(TESTS)))
vpath %.cc $(ROOT)/ps5/ui .
vpath %.c $(ROOT)/ps5/src

.PHONY: test clean
test: $(OUT)/ps5-tests
	./$(OUT)/ps5-tests

$(OUT)/ps5-tests: $(OBJS)
	$(CXX) $(SANFLAGS) $(OBJS) -o $@

$(OUT)/%.cc.o: %.cc ps5_test.h $(ROOT)/ps5/ui/xog_ui.h | $(OUT)
	$(CXX) $(CXXFLAGS) $(SANFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

$(OUT)/%.c.o: %.c | $(OUT)
	$(CC) $(CFLAGS) $(SANFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

# compiler-written header dependencies (-MMD -MP): a header change rebuilds what includes it
-include $(OBJS:.o=.d)

$(OUT):
	mkdir -p $@

clean:
	rm -rf build
