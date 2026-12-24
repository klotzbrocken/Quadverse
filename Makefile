# Baut Spiellogik (Server) und Darstellung (Client) als native Mac-Bibliotheken.
Q := game/code
ARCH := aarch64
OUT := build
CFLAGS := -arch arm64 -O2 -g -fvisibility=hidden -fno-strict-aliasing -fsigned-char -Wall -Wno-unknown-pragmas -MMD -MP -DPRODUCT_VERSION=\"quadverse\"
SHARED := $(Q)/qcommon/q_math.c $(Q)/qcommon/q_shared.c
GAME := $(filter-out %/bg_lib.c %/g_rankings.c,$(wildcard $(Q)/game/*.c)) $(SHARED)
CGAME := $(filter-out %/cg_newdraw.c,$(wildcard $(Q)/cgame/*.c)) $(Q)/game/bg_era.c $(Q)/game/bg_misc.c $(Q)/game/bg_pmove.c $(Q)/game/bg_slidemove.c $(SHARED)
GOBJ := $(GAME:$(Q)/%.c=$(OUT)/qagame/%.o)
COBJ := $(CGAME:$(Q)/%.c=$(OUT)/cgame/%.o)

all: $(OUT)/qagame$(ARCH).dylib $(OUT)/cgame$(ARCH).dylib
$(OUT)/qagame$(ARCH).dylib: $(GOBJ)
	$(CC) -arch arm64 -dynamiclib -o $@ $^
$(OUT)/cgame$(ARCH).dylib: $(COBJ)
	$(CC) -arch arm64 -dynamiclib -o $@ $^
$(OUT)/qagame/%.o: $(Q)/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -DQAGAME -c $< -o $@
$(OUT)/cgame/%.o: $(Q)/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -DCGAME -c $< -o $@
engine:
	$(MAKE) -C engine -j8 BUILD_SERVER=1 USE_RENDERER_DLOPEN=1 RENDERER_DEFAULT=vulkan USE_OPENGL=0
clean:
	rm -rf $(OUT)
.PHONY: all engine clean
-include $(GOBJ:.o=.d) $(COBJ:.o=.d)

test: all
	$(CC) -arch arm64 -g -fsigned-char -DQAGAME -o $(OUT)/bewegung tests/bewegung.c $(Q)/game/bg_era.c $(Q)/game/bg_misc.c $(Q)/game/bg_pmove.c $(Q)/game/bg_slidemove.c $(SHARED) -w && $(OUT)/bewegung
