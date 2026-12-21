# Host unit tests for XPSemu's PS5 layer: `make -C tests/ps5` (Linux or macOS, any C++20 compiler).
# They build the real sources below on this computer; nothing PS5-specific is needed.
ROOT := ../..
CXX ?= c++
CC ?= cc
CXXFLAGS ?= -std=gnu++20 -O1 -g -Wall -Wno-unused-function
CFLAGS ?= -std=gnu11 -O1 -g -w
INCLUDES := -I$(ROOT)/ps5/ui -I$(ROOT)/ps5/src -I$(ROOT)/ps5/include -I$(ROOT)/ui/thirdparty/stb_image \
            -I$(ROOT)/ui/thirdparty/fpng -I$(ROOT)/ui/thirdparty/fa -I$(ROOT)/third_party/imgui \
            -I$(ROOT)/core
OUT := build

SOURCES := $(ROOT)/ps5/ui/settings.cc $(ROOT)/ps5/ui/dashboard-start.cc $(ROOT)/ps5/ui/game-profile.cc \
           $(ROOT)/ps5/ui/insignia-zones.cc
C_SOURCES := $(ROOT)/ps5/src/padmap_ps5.c $(ROOT)/core/native/net/names.c
TESTS := main.cc test_settings.cc test_dashboard_start.cc test_game_profile.cc test_insignia.cc

OBJS := $(patsubst %,$(OUT)/%.o,$(notdir $(SOURCES) $(C_SOURCES) $(TESTS)))
vpath %.cc $(ROOT)/ps5/ui .
vpath %.c $(ROOT)/ps5/src $(ROOT)/core/native/net

.PHONY: test clean
test: $(OUT)/ps5-tests
	./$(OUT)/ps5-tests

$(OUT)/ps5-tests: $(OBJS)
	$(CXX) $(OBJS) -lpthread -o $@

$(OUT)/%.cc.o: %.cc ps5_test.h $(ROOT)/ps5/ui/xog_ui.h | $(OUT)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(OUT)/%.c.o: %.c | $(OUT)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf $(OUT)
