# Baut Spiellogik (Server) und Darstellung (Client) als native Mac-Bibliotheken, mit `make WIN=1` für Windows.
Q := game/code
ifdef WIN
CC := x86_64-w64-mingw32-gcc
ARCH := x86_64
LIB := dll
OUT := build/win
LDSHARED := -shared -static-libgcc -Wl,--dynamicbase,--nxcompat
else
ARCH := aarch64
LIB := dylib
OUT := build
ZIEL := -arch arm64
LDSHARED := $(ZIEL) -dynamiclib
endif
CFLAGS := $(ZIEL) -O2 -g -fvisibility=hidden -fno-strict-aliasing -fsigned-char -Wall -Wno-unknown-pragmas -MMD -MP -DPRODUCT_VERSION=\"quadverse\"
SHARED := $(Q)/qcommon/q_math.c $(Q)/qcommon/q_shared.c
GAME := $(filter-out %/bg_lib.c %/g_rankings.c,$(wildcard $(Q)/game/*.c)) $(SHARED)
CGAME := $(filter-out %/cg_newdraw.c,$(wildcard $(Q)/cgame/*.c)) $(Q)/game/bg_era.c $(Q)/game/bg_misc.c $(Q)/game/bg_pmove.c $(Q)/game/bg_slidemove.c $(SHARED)
GOBJ := $(GAME:$(Q)/%.c=$(OUT)/qagame/%.o)
COBJ := $(CGAME:$(Q)/%.c=$(OUT)/cgame/%.o)

all: $(OUT)/qagame$(ARCH).$(LIB) $(OUT)/cgame$(ARCH).$(LIB)
$(OUT)/qagame$(ARCH).$(LIB): $(GOBJ)
	$(CC) $(LDSHARED) -o $@ $^
$(OUT)/cgame$(ARCH).$(LIB): $(COBJ)
	$(CC) $(LDSHARED) -o $@ $^
$(OUT)/qagame/%.o: $(Q)/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -DQAGAME -c $< -o $@
$(OUT)/cgame/%.o: $(Q)/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -DCGAME -c $< -o $@
engine:
	$(MAKE) -C engine -j8 BUILD_SERVER=1 USE_RENDERER_DLOPEN=1 RENDERER_DEFAULT=vulkan USE_OPENGL=0
QV ?= 0.10.0
komma := ,
engine-win:   # ohne SDL und curl, die Engine spricht Windows direkt an
	$(MAKE) -C engine -j8 WINDRES='x86_64-w64-mingw32-windres -DQV=$(QV) -DQV_ZAHL=$(subst .,$(komma),$(QV)),0' PLATFORM=mingw64 COMPILE_ARCH=x86_64 ARCH=x86_64 USE_SDL=0 USE_CURL=0 USE_SYSTEM_OGG=0 USE_SYSTEM_VORBIS=0 BUILD_SERVER=0 USE_RENDERER_DLOPEN=1 RENDERER_DEFAULT=vulkan USE_OPENGL=0
# Die Quelldateien stehen in bspc/Makefile. Die alten Windows-Zweige mischen Griffe (HWND statt HANDLE), das ist hier harmlos. Ohne -ffast-math: damit bricht bspc auf x86 an Facing Worlds ab.
$(OUT)/bspc.exe: $(wildcard bspc/*.c bspc/deps/*/*.c)
	@mkdir -p $(@D)
	cd bspc && $(CC) -Dstricmp=_stricmp -DCom_Memcpy=memcpy -DCom_Memset=memset -DMAC_STATIC= -DQDECL= -DWIN32 -DBSPC -DNDEBUG -std=gnu17 -fno-common -I. -Ideps -w -Wno-incompatible-pointer-types -O3 -static -s -o ../$@ $$(make -pn 2>/dev/null | sed -n 's/^GAME_OBJS = //p' | sed 's/\.o/.c/g')
clean:
	rm -rf $(OUT)
.PHONY: all engine engine-win clean
-include $(GOBJ:.o=.d) $(COBJ:.o=.d)

test: all
	$(CC) -arch arm64 -g -fsigned-char -DQAGAME -o $(OUT)/bewegung tests/bewegung.c $(Q)/game/bg_era.c $(Q)/game/bg_misc.c $(Q)/game/bg_pmove.c $(Q)/game/bg_slidemove.c $(SHARED) -w && $(OUT)/bewegung
	$(CC) -arch arm64 -g -fsigned-char -DQAGAME -w -o $(OUT)/rueckstoss tests/rueckstoss.c $(GOBJ) && $(OUT)/rueckstoss
	$(CC) -arch arm64 -g -fsigned-char -DQAGAME -w -o $(OUT)/streuung tests/streuung.c $(GOBJ) && $(OUT)/streuung
	$(CC) -arch arm64 -g -fsigned-char -DQAGAME -w -o $(OUT)/fundstuecke tests/fundstuecke.c $(GOBJ) && $(OUT)/fundstuecke
	$(CC) -arch arm64 -g -fsigned-char -DQAGAME -w -o $(OUT)/waffenwahl tests/waffenwahl.c $(GOBJ) && $(OUT)/waffenwahl
	$(CC) -arch arm64 -g -fsigned-char -DQAGAME -w -o $(OUT)/sterben tests/sterben.c $(GOBJ) && $(OUT)/sterben
	$(CC) -arch arm64 -fsigned-char -DQAGAME -w -o $(OUT)/werte tests/werte.c $(Q)/game/bg_era.c $(Q)/game/bg_misc.c $(SHARED) && $(OUT)/werte | diff - app/Sources/Quadverse/Resources/aeren.txt && echo "ok    Info-Tab zeigt die Zahlen des Spiels"
