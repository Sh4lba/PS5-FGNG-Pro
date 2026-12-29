# ps5-framegen-ng - build
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   make test            host tests, release and debug flavour
#   make gen             generated files: shader switch block, docs/SWITCHES.md
#   make core test-inject  the in-game stub and core, and their run on the PC against a stand-in game and GPU
#   make shaders         every .comp -> SPIR-V -> PS5 GPU code (needs glslangValidator, spirv-opt, PSBC_DIR)
#   make loader          the payload ELF, both flavours (needs PS5_PAYLOAD_SDK)
#   make check-release   proves that no debug text, and none of the debug build's pause pictures, is inside a release file
#   make all             everything above
#
# Two flavours of everything, in build/release and build/debug. The debug flavour defines NG_DEBUG_BUILD;
# nothing else differs in the build.

BUILD   ?= build
ifeq ($(shell uname),Darwin)
# macOS names a file's time st_mtimespec, and its clang also reports unused static functions of the test files
HOSTCC  := cc -Dst_mtim=st_mtimespec -Wno-error=unused-function
endif
HOSTCC  ?= cc
HOSTCXX ?= c++
# the shaders' C++ versions are compared bit by bit with what is expected: no fused multiply-add (clang's default on arm64)
HOSTFP  := -ffp-contract=off
PY      ?= python3 -I
WARN    := -Wall -Wextra -Werror
FLAVOURS := release debug
DEF_release :=
DEF_debug   := -DNG_DEBUG_BUILD

SWITCH_SRC := switches/switches.def common/ng_switch.h common/ng_switch.c
COMMON_C   := common/ng_switch.c
PATCH_C    := loader/patch.c loader/xml.c games/patch_sets.c games/gta6/patches.c games/gta6/patches_gen.c \
              games/gta6/patches_vipatch.c
GAMETAB_C  := loader/gametab.c loader/reset.c games/gametabs.c games/gta6/gametab_gen.c
# NG's texels for the pause menu's image (pause_image = 2), made at build time: the one-line mark FGNG at the VI's top in
# its two looks (pink outline, sunset), each laid out for path D's quad grown 2 times (the release's 200 %) and at the
# VI's own size (a quad the scale was refused for), the pink ones in every build and the sunset ones (pause_image_style
# = 1) in the debug build; and the debug build's test card and the same mark for a quad grown 3 times (pause_image_scale
# 250 and above). A release build never names the debug ones, so the linker's --gc-sections leaves them out of its loader
PAUSE_PICTURES := pause_pink_line pause_sunset_line pause_card \
                  pause_pink_x2 pause_pink_x3 pause_sunset_x2 pause_sunset_x3
PAUSE_BINS     := $(foreach p,$(PAUSE_PICTURES),$(BUILD)/$(p).bin)
PAUSE_IMAGE_C  := $(foreach p,$(PAUSE_PICTURES),$(BUILD)/gen/$(p)_bin.c)
EXTRAS_C   := loader/hitch.c loader/preset.c loader/report.c loader/screen.c loader/timeline.c loader/restart.c
# the settings page (loader/web.c) and its QR code; the page itself is made for each build ($(BUILD)/<flavour>/gen/webui_bin.c)
WEB_C      := loader/web.c common/ng_qr.c
# the settings card's glyphs (core/textgrid.c tq_card) and their licence (the Ubuntu Font Licence 1.0), kept in this
# tree: `make gen-card` makes them again (Pillow and the font Ubuntu Sans). Here, before the rules that use them
CARD_GLYPHS  := assets/card_glyphs.bin
CARD_LICENCE := assets/card_glyphs.LICENCE.txt
WEB_SRC    := web/index.html tools/gen_webui.py switches/switches.def
LIFE_C     := loader/life.c loader/blackbox.c
GAMES_C    := games/games.c games/gta6/game.c games/gta6/01.003.000/game.c
LOADER_C   := loader/main.c loader/inject.c $(LIFE_C) loader/place.c loader/sensors.c loader/uiscan.c loader/text.c $(GAMES_C) $(COMMON_C) $(PATCH_C) \
              $(GAMETAB_C) loader/extras.c $(EXTRAS_C) loader/live.c loader/budget.c $(WEB_C)

.PHONY: all test test-inject gen ngsc shaders core loader check-release clean gen-patches gen-gametab gen-vipatch gen-card
all: gen test shaders core test-inject loader check-release

# --- generated files ---
gen: docs/SWITCHES.md $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/gen/ng_switches.glsl)

docs/SWITCHES.md: switches/switches.def tools/gen_switches.py
	$(PY) tools/gen_switches.py docs $< $@

$(BUILD)/release/gen/ng_switches.glsl: switches/switches.def tools/gen_switches.py
	@mkdir -p $(@D)
	$(PY) tools/gen_switches.py glsl $< $@

$(BUILD)/debug/gen/ng_switches.glsl: switches/switches.def tools/gen_switches.py
	@mkdir -p $(@D)
	$(PY) tools/gen_switches.py glsl $< $@ --debug

# --- host tests ---
# en un Mac, tambien las pasadas de FGNG en su GPU (prototipo/mac/metal.sh)
ifeq ($(shell uname),Darwin)
METAL_TEST := $(BUILD)/host/metal_test.ok
endif
test: $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/host/switch_test.ok) $(BUILD)/host/gpu_test.ok $(BUILD)/host/place_test.ok \
      $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/host/patch_test.ok) $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/host/gametab_test.ok) \
      $(BUILD)/host/gametab_gen_test.ok $(BUILD)/host/text_test.ok $(BUILD)/host/fence_test.ok $(BUILD)/host/dataonly_test.ok $(BUILD)/host/undo_test.ok $(BUILD)/host/hold_test.ok $(BUILD)/host/blackbox_test.ok $(BUILD)/host/uiscan_test.ok $(BUILD)/host/budget_test.ok $(BUILD)/host/hud_test.ok $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/host/extras_test.ok) \
      $(BUILD)/host/qr_test.ok $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/host/web_test.ok) \
      $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/host/life_test.ok) $(BUILD)/host/layout_test.ok $(BUILD)/host/spare_test.ok $(BUILD)/host/antilag_test.ok \
      $(BUILD)/host/fx_test.ok $(BUILD)/host/pause_image_test.ok $(BUILD)/host/motion_test.ok $(BUILD)/host/fsr3_hud_test.ok \
      $(BUILD)/host/fsr3_uimo_test.ok $(BUILD)/host/fsr3_shadow_test.ok $(BUILD)/host/sensors_test.ok \
      $(BUILD)/host/post_test.ok $(BUILD)/host/prototipo_test.ok \
      $(BUILD)/host/prototipo_ps5_test.ok $(BUILD)/host/prototipo_consola_test.ok $(BUILD)/host/prototipo_app_test.ok \
      $(BUILD)/host/sonda_test.ok $(BUILD)/host/arranque_test.ok $(BUILD)/host/lectura_test.ok $(BUILD)/host/lectura_hilos_test.ok \
      $(BUILD)/host/compacto_test.ok $(BUILD)/host/compacto_prototipo_test.ok $(BUILD)/host/cronologia_test.ok $(BUILD)/host/seguimiento_test.ok $(BUILD)/host/presupuesto_test.ok $(BUILD)/host/ritmo_vrr_test.ok $(BUILD)/host/prototipo_vrr_test.ok $(METAL_TEST)

# the pause image's texels (tools/gen_pause_image.py checks its own output), as C arrays for the loader
$(PAUSE_BINS) &: tools/gen_pause_image.py tools/gen_sunset.py tools/gen_font.py
	@mkdir -p $(BUILD)
	$(PY) tools/gen_pause_image.py $(PAUSE_BINS)

$(BUILD)/gen/pause_%_bin.c: $(BUILD)/pause_%.bin tools/bin2c.py
	@mkdir -p $(@D)
	$(PY) tools/bin2c.py ng_pause_$*_bin $< $@

# the texels decoded again by a decoder of the test's own: the format, the tiling, the art's place and size, its colour
# and alpha (exact for the pink) or its error against the tool's source picture (the sunset), the padding; and the
# tool run again for the same bytes
$(BUILD)/host/pause_image_test.ok: tests/host/pause_image_test.py $(PAUSE_BINS) games/gta6/gametab.py tools/gen_pause_image.py \
                                   tools/gen_sunset.py tools/gen_font.py
	@mkdir -p $(@D)
	$(PY) tests/host/pause_image_test.py $(PAUSE_BINS) games/gta6
	@touch $@

# common/ng_spare.h, the chain over NG's blocks in the game's spare data: every NG_..._OFFSET of common/ is in it (as a
# block's start and as the end of the block before it), the test builds as it is, and it fails to build with each block
# moved onto a neighbour, by a static assert (not by any other error)
SPARE_BREAKS := 1 2 3 4 5 6
$(BUILD)/host/spare_test.ok: tests/host/spare_test.c $(wildcard common/*.h)
	@mkdir -p $(@D)
	@names=$$(grep -ho 'define NG_[A-Z0-9_]*_OFFSET' common/*.h | sed 's/define //' | sort -u); \
	[ -n "$$names" ] || { echo "FAILED spare_test: no NG_..._OFFSET found in common/ (the check is blind)"; exit 1; }; \
	for n in $$names; do \
	    c=$$(grep -c "^_Static_assert(.*$$n" common/ng_spare.h); \
	    if [ "$$c" -lt 2 ]; then echo "FAILED spare_test: $$n is not in the chain of common/ng_spare.h (as a start and as an end)"; exit 1; fi; done
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/spare_test.c
	$(@:.ok=)
	@for b in $(SPARE_BREAKS); do \
	    if $(HOSTCC) -fsyntax-only -DBREAK=$$b tests/host/spare_test.c 2>/dev/null; then \
	        echo "FAILED spare_test: BREAK=$$b compiled (a link of common/ng_spare.h is missing)"; exit 1; fi; \
	    out=$$($(HOSTCC) -fsyntax-only -DBREAK=$$b tests/host/spare_test.c 2>&1); \
	    all=$$(printf '%s\n' "$$out" | grep -c 'error:'); asserts=$$(printf '%s\n' "$$out" | grep -c 'error: static assertion failed'); \
	    if [ "$$asserts" -eq 0 ] || [ "$$all" -ne "$$asserts" ]; then \
	        echo "FAILED spare_test: BREAK=$$b failed for another reason than a static assert"; exit 1; fi; done
	@echo "ok spare_test: $(words $(SPARE_BREAKS)) moved blocks refused"
	@touch $@

# core/layout.h: the test builds as it is, and fails to build with each region moved into its neighbour, by a static
# assert (not by any other error)
LAYOUT_BREAKS := 1 2 3 4 5 6
$(BUILD)/host/layout_test.ok: tests/host/layout_test.c $(wildcard core/*.h common/*.h gpu/*.h)
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/layout_test.c
	$(@:.ok=)
	@for b in $(LAYOUT_BREAKS); do \
	    if $(HOSTCC) -fsyntax-only -DBREAK=$$b tests/host/layout_test.c 2>/dev/null; then \
	        echo "FAILED layout_test: BREAK=$$b compiled (an assert of core/layout.h is missing)"; exit 1; fi; \
	    out=$$($(HOSTCC) -fsyntax-only -DBREAK=$$b tests/host/layout_test.c 2>&1); \
	    all=$$(printf '%s\n' "$$out" | grep -c 'error:'); asserts=$$(printf '%s\n' "$$out" | grep -c 'error: static assertion failed'); \
	    if [ "$$asserts" -eq 0 ] || [ "$$all" -ne "$$asserts" ]; then \
	        echo "FAILED layout_test: BREAK=$$b failed for another reason than a static assert"; exit 1; fi; done
	@echo "ok layout_test: $(words $(LAYOUT_BREAKS)) moved regions refused"
	@touch $@

# no write into a game that is on its way out (loader/fence.h); reads and writes only by the system's call, the raw
# way only into a stopped game, short copies seen (loader/access.h)
$(BUILD)/host/fence_test.ok: tests/host/fence_test.c loader/fence.h loader/access.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/fence_test.c
	$(@:.ok=)
	@touch $@

# a version known by its data only (loader/dataonly.h): told from two words, no other read, no write by any way
$(BUILD)/host/dataonly_test.ok: tests/host/dataonly_test.c loader/dataonly.h loader/access.h loader/fence.h common/ng_game.h $(GAMES_C)
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/dataonly_test.c $(GAMES_C)
	$(@:.ok=)
	@touch $@

# a slot NG may have pointed at its blob is never taken as the game's; the launch's changes all or none; settings and
# the stop request written again until one went in (loader/undo.h)
$(BUILD)/host/undo_test.ok: tests/host/undo_test.c loader/undo.h common/ng_inject.h common/ng_game.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/undo_test.c
	$(@:.ok=)
	@touch $@

# the console's readings (loader/sensors.c): CPU use over the time since the sample before, none over a pause in
# sampling. The system calls are the test's; the SDK header's two lookups come from tests/host/stub, and the link puts
# the test's clock in clock_gettime's place
$(BUILD)/host/sensors_test.ok: tests/host/sensors_test.c tests/host/stub/ps5/kernel.h loader/sensors.c loader/sensors.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -Itests/host/stub -Wl,--wrap=clock_gettime -o $(@:.ok=) tests/host/sensors_test.c loader/sensors.c
	$(@:.ok=)
	@touch $@

# the game held stopped for NG's writes (loader/hold.h): a stop's passes, the launch's stops again after one that did
# not hold (never for a traced game), the black box's line and the player's text when it gives up
$(BUILD)/host/hold_test.ok: tests/host/hold_test.c loader/hold.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/hold_test.c
	$(@:.ok=)
	@touch $@

# the log that survives a console crash (loader/blackbox.c): its lines, its two clocks, its size limit. The test writes
# into $(BUILD)/host/blackbox and replaces its files on each run
$(BUILD)/host/blackbox_test.ok: tests/host/blackbox_test.c loader/blackbox.c loader/blackbox.h
	@mkdir -p $(@D)/blackbox
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/blackbox_test.c loader/blackbox.c
	$(@:.ok=) $(@D)/blackbox
	@touch $@

# MOTION's HUD decisions: shaders/common/ng_hud.glsl is valid C as well as GLSL, its logic runs here as the shaders run it;
# core/ui.c's flags must equal its own, and the shaders must call it where they decide
HUD_TEXTS := core/ui.c shaders/motion/resolve.comp shaders/motion/hdr.glsl shaders/motion/uihud.comp \
             shaders/motion/uiexact.glsl shaders/motion/hold.glsl shaders/motion/uimotion.comp shaders/fsr3/hud.comp \
             shaders/fsr3/fi_resolve.comp shaders/fsr3/uimotion.comp shaders/post/sharpen.comp core/post.c core/fsr3.c
$(BUILD)/host/hud_test.ok: tests/host/hud_test.c shaders/common/ng_hud.glsl $(HUD_TEXTS)
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/hud_test.c
	$(@:.ok=) $(HUD_TEXTS)
	@touch $@

# the UI layer's search leaves a game alone that has none: walks slow down, counters written on change (loader/uiscan.c)
$(BUILD)/host/uiscan_test.ok: tests/host/uiscan_test.c loader/uiscan.c loader/uiscan.h common/ng_ui.h common/ng_game.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/uiscan_test.c loader/uiscan.c
	$(@:.ok=)
	@touch $@

# the game's own count of its GPU memory (loader/budget.c) against a stand-in game: read only behind the profile's
# proofs, a line when the most so far grew or the check's mark was seen
$(BUILD)/host/budget_test.ok: tests/host/budget_test.c loader/budget.c loader/budget.h games/gta6/game.c common/ng_game.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/budget_test.c loader/budget.c games/gta6/game.c
	$(@:.ok=)
	@touch $@

# the settings page's QR code (common/ng_qr.c): every length read back by the test's own reader, and a few codes by a
# library's (OpenCV, when this PC's Python has it)
$(BUILD)/host/qr_test.ok: tests/host/qr_test.c tests/host/qr_decode.py common/ng_qr.c common/ng_qr.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/qr_test.c common/ng_qr.c
	$(@:.ok=)
	$(PY) tests/host/qr_decode.py $(@:.ok=)
	@touch $@

# the settings page (loader/web.c): its pieces, and the server answering over the loopback with the page of this build.
# The test writes its files into $(BUILD)/<flavour>/host/web and replaces them on each run
define WEB_TEST
$(BUILD)/$(1)/gen/webui_bin.c: $(WEB_SRC)
	@mkdir -p $$(@D)
	$(PY) tools/gen_webui.py switches/switches.def web/index.html $$@ $(if $(filter debug,$(1)),--debug)

$(BUILD)/$(1)/host/web_test.ok: tests/host/web_test.c $(WEB_C) loader/web.h loader/preset.c loader/preset.h common/ng_webqr.h common/ng_qr.h \
                                $(BUILD)/$(1)/gen/webui_bin.c $(SWITCH_SRC)
	@mkdir -p $$(@D)/web
	$(HOSTCC) -O1 -g $(WARN) $(DEF_$(1)) -o $$(@:.ok=) tests/host/web_test.c $(WEB_C) loader/preset.c $(COMMON_C) $(BUILD)/$(1)/gen/webui_bin.c
	$$(@:.ok=) $$(@D)/web
	@touch $$@
endef
$(foreach f,$(FLAVOURS),$(eval $(call WEB_TEST,$(f))))

# the text layer's grid, upload choice, stats lines, graph, banner and intro clocks (core/textgrid.c, core/textinfo.c)
# (and the sunset picture as the pass reads it, the counter's place against the game's HUD boxes)
$(BUILD)/host/text_test.ok: tests/host/text_test.c core/textgrid.c core/textinfo.c core/text.h common/ng_text.h common/ng_stats.h \
                            common/ng_qr.c common/ng_qr.h $(BUILD)/text_sunset.bin shaders/common/ng_hud.glsl shaders/post/sharpen.comp \
                            $(CARD_GLYPHS)
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/text_test.c core/textgrid.c core/textinfo.c common/ng_qr.c
	$(@:.ok=) $(BUILD)/text_sunset.bin shaders/post/sharpen.comp core/textinfo.c $(CARD_GLYPHS)
	@touch $@

# Anti-Lag's pacer (core/antilag.c) against a fake clock, a fake GPU and a fake game
$(BUILD)/host/antilag_test.ok: tests/host/antilag_test.c core/antilag.c core/antilag.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/antilag_test.c core/antilag.c
	$(@:.ok=)
	@touch $@

# the L3+R3 effect's fix (core/fx.c) against a stand-in game: its objects, descriptor heap and mappings
$(BUILD)/host/fx_test.ok: tests/host/fx_test.c core/fx.c core/fx.h common/ng_fx.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/fx_test.c core/fx.c
	$(@:.ok=)
	@touch $@

# the text layer's font, drawn at build time (no font file)
$(BUILD)/text_font.bin: tools/gen_font.py
	@mkdir -p $(@D)
	$(PY) tools/gen_font.py $@

# the settings card's glyphs again (CARD_GLYPHS above): python3 -P (3.11 or later), not -I, as Pillow may be the
# user's own install; Pillow with raqm (the title's kerning) and the font Ubuntu Sans (fonts-ubuntu 0.869 or later)
gen-card:
	python3 -P tools/gen_card.py $(CARD_GLYPHS) --licence $(CARD_LICENCE)

# the intro's sunset look (intro_style 1), drawn at build time from the mark's letters (no picture file)
$(BUILD)/text_sunset.bin: tools/gen_sunset.py tools/gen_font.py
	@mkdir -p $(@D)
	$(PY) tools/gen_sunset.py $@

$(BUILD)/host/place_test.ok: tests/host/place_test.c loader/place.c loader/place.h games/gta6/game.c common/ng_game.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/place_test.c loader/place.c games/gta6/game.c
	$(@:.ok=)
	@touch $@

$(BUILD)/host/gpu_test.ok: tests/host/gpu_test.c gpu/ng_gpu_words.c gpu/ng_gpu.h common/ng_shader_file.h
	@mkdir -p $(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $(@:.ok=) tests/host/gpu_test.c gpu/ng_gpu_words.c
	$(@:.ok=)
	@touch $@

# MOTION's shaders run on the PC (tests/host/motion_test.cpp): each pass's .comp as C++ by tools/glsl2cpp.py, in
# $(BUILD)/host/motion. The generated code is the shader's own, so it is built without warnings; the test with them.
# An entry is name:file[:-DNAME=VALUE ...]; both resolves with the debug views (the tests read them)
MOTION_HOST := snap:snap.comp prep:clear.comp:-DPREP=1 keys:scatter.comp write:scatter.comp:-DWRITE=1 \
               down:down.comp up:up.comp holes:holes.comp resolve:resolve.comp:-DNG_DEBUG_BUILD=1 hud0:uihud.comp:-DHALF=0 \
               uimo0:uimotion.comp:-DHALF=0 uimo1:uimotion.comp:-DHALF=1 resolveh:resolve.comp:-DNG_HDR=1:-DNG_DEBUG_BUILD=1 \
               hud1:uihud.comp:-DHALF=1
$(BUILD)/host/motion_test.ok: tests/host/motion_test.cpp tests/host/glsl.hpp tests/host/chase_scene.hpp tools/glsl2cpp.py core/motion_flags.h $(SWITCH_SRC) \
                              $(wildcard shaders/motion/*.comp shaders/motion/*.glsl shaders/common/*.glsl)
	@mkdir -p $(BUILD)/host/motion
	@set -e; for p in $(MOTION_HOST); do \
	    n=$${p%%:*}; r=$${p#*:}; f=$${r%%:*}; d=$${r#$$f}; d=$$(echo "$$d" | tr ':' ' '); \
	    $(PY) tools/glsl2cpp.py shaders/motion/$$f pass_$$n $(BUILD)/host/motion/$$n.cpp $$d; \
	    $(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -w -Itests/host -c -o $(BUILD)/host/motion/$$n.o $(BUILD)/host/motion/$$n.cpp; \
	done
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -g $(WARN) -Itests/host -o $(@:.ok=) tests/host/motion_test.cpp \
	    $(foreach p,$(MOTION_HOST),$(BUILD)/host/motion/$(firstword $(subst :, ,$(p))).o)
	$(@:.ok=)
	@touch $@

# The prototype (prototipo/): its scene and FGNG's MOTION passes, in the order of prototipo/plan.c, on the PC. The frame
# they make half way between two game frames against the scene drawn at that time; $(BUILD)/host/prototipo/medir also
# measures more pairs and writes pictures and video (the top of prototipo/mac/medir.cpp)
PROTO_HOST := color:prototipo/escena.comp vectores:prototipo/escena.comp:-DVECTORES=1 snap:motion/snap.comp \
              prep:motion/clear.comp:-DPREP=1 clear:motion/clear.comp keys:motion/scatter.comp write:motion/scatter.comp:-DWRITE=1 \
              down:motion/down.comp up:motion/up.comp holes:motion/holes.comp resolve:motion/resolve.comp
$(BUILD)/host/prototipo_test.ok: prototipo/mac/medir.cpp prototipo/plan.c prototipo/plan.h prototipo/escena.h tests/host/glsl.hpp \
                                 tools/glsl2cpp.py core/motion_flags.h $(SWITCH_SRC) \
                                 $(wildcard shaders/prototipo/*.comp shaders/motion/*.comp shaders/motion/*.glsl shaders/common/*.glsl)
	@mkdir -p $(BUILD)/host/prototipo
	@set -e; for p in $(PROTO_HOST); do \
	    n=$${p%%:*}; r=$${p#*:}; f=$${r%%:*}; d=$${r#$$f}; d=$$(echo "$$d" | tr ':' ' '); \
	    $(PY) tools/glsl2cpp.py shaders/$$f pass_$$n $(BUILD)/host/prototipo/$$n.cpp $$d; \
	    $(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -w -Itests/host -c -o $(BUILD)/host/prototipo/$$n.o $(BUILD)/host/prototipo/$$n.cpp; \
	done
	$(HOSTCC) -O2 $(WARN) -c -o $(BUILD)/host/prototipo/plan.o prototipo/plan.c
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 $(WARN) -Itests/host -o $(BUILD)/host/prototipo/medir prototipo/mac/medir.cpp \
	    $(BUILD)/host/prototipo/plan.o $(foreach p,$(PROTO_HOST),$(BUILD)/host/prototipo/$(firstword $(subst :, ,$(p))).o)
	$(BUILD)/host/prototipo/medir prueba
	@touch $@

# POST's pass (shaders/post/sharpen.comp) on the PC, the 8-bit shader and its 10-bit variant by tools/glsl2cpp.py as
# MOTION's above (the settings' block fields from the release flavour's generated ng_switches.glsl)
$(BUILD)/host/post_test.ok: tests/host/post_test.cpp tests/host/glsl.hpp tools/glsl2cpp.py shaders/post/sharpen.comp \
                            shaders/common/ng_frame.glsl shaders/common/ng_hud.glsl $(BUILD)/release/gen/ng_switches.glsl
	@mkdir -p $(BUILD)/host/post
	@set -e; for n in 0 1; do \
	    $(PY) tools/glsl2cpp.py shaders/post/sharpen.comp pass_sharpen$$n $(BUILD)/host/post/sharpen$$n.cpp -DNG_HDR=$$n \
	        -I$(BUILD)/release/gen; \
	    $(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -w -Itests/host -c -o $(BUILD)/host/post/sharpen$$n.o $(BUILD)/host/post/sharpen$$n.cpp; \
	done
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -g $(WARN) -Itests/host -I$(BUILD)/release/gen -o $(@:.ok=) tests/host/post_test.cpp \
	    $(BUILD)/host/post/sharpen0.o $(BUILD)/host/post/sharpen1.o
	$(@:.ok=)
	@touch $@

# FSR3's HUD check (shaders/fsr3/hud.comp) on the PC, both halves by tools/glsl2cpp.py as MOTION's above; and the
# MV-corruption counters' place in the tags (shaders/fsr3/fsr3_mvc.glsl) with the prep a frame ahead of the flip
$(BUILD)/host/fsr3_hud_test.ok: tests/host/fsr3_hud_test.cpp tests/host/glsl.hpp tools/glsl2cpp.py shaders/fsr3/hud.comp \
                                shaders/fsr3/fsr3_block.glsl shaders/fsr3/fsr3_mvc.glsl shaders/fsr3/fi_resolve.comp \
                                shaders/fsr3/fi_mv_prep.comp core/fsr3.c
	@mkdir -p $(BUILD)/host/fsr3
	@set -e; for n in 0 1; do \
	    $(PY) tools/glsl2cpp.py shaders/fsr3/hud.comp pass_hud$$n $(BUILD)/host/fsr3/hud$$n.cpp -DHALF=$$n; \
	    $(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -w -Itests/host -c -o $(BUILD)/host/fsr3/hud$$n.o $(BUILD)/host/fsr3/hud$$n.cpp; \
	done
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -g $(WARN) -Itests/host -o $(@:.ok=) tests/host/fsr3_hud_test.cpp \
	    $(BUILD)/host/fsr3/hud0.o $(BUILD)/host/fsr3/hud1.o
	$(@:.ok=) shaders/fsr3/fi_resolve.comp core/fsr3.c shaders/fsr3/fi_mv_prep.comp
	@touch $@

define HOST_TEST
$(BUILD)/$(1)/host/switch_test.ok: tests/host/switch_test.c $(SWITCH_SRC) common/ng_launch.h
	@mkdir -p $$(@D)
	$(HOSTCC) -O1 -g $(WARN) $(DEF_$(1)) -o $$(@:.ok=) tests/host/switch_test.c $(COMMON_C)
	$$(@:.ok=)
	@touch $$@
endef
$(foreach f,$(FLAVOURS),$(eval $(call HOST_TEST,$(f))))

# the game patches: the applier and the XML reader against a stand-in game in memory
define PATCH_TEST
$(BUILD)/$(1)/host/patch_test.ok: tests/host/patch_test.c $(PATCH_C) loader/place.c games/gta6/game.c $(SWITCH_SRC) \
                                  $(wildcard loader/*.h common/*.h games/gta6/*.h)
	@mkdir -p $$(@D)
	$(HOSTCC) -O1 -g $(WARN) $(DEF_$(1)) -o $$(@:.ok=) tests/host/patch_test.c $(filter-out games/patch_sets.c,$(PATCH_C)) \
	    loader/place.c games/gta6/game.c $(COMMON_C)
	$$(@:.ok=) $$(@D)/patch_test.d
	@touch $$@
endef
$(foreach f,$(FLAVOURS),$(eval $(call PATCH_TEST,$(f))))

# FGNG's rows in the game's Settings menu: the loader side against a stand-in game
define GAMETAB_TEST
$(BUILD)/$(1)/host/gametab_test.ok: tests/host/gametab_test.c $(GAMETAB_C) loader/preset.c $(PATCH_C) loader/place.c games/gta6/game.c $(SWITCH_SRC) \
                                    $(wildcard loader/*.h common/*.h) $(PAUSE_IMAGE_C)
	@mkdir -p $$(@D)
	$(HOSTCC) -O1 -g $(WARN) $(DEF_$(1)) -o $$(@:.ok=) tests/host/gametab_test.c $(GAMETAB_C) loader/preset.c $(PATCH_C) loader/place.c \
	    games/gta6/game.c $(COMMON_C) $(PAUSE_IMAGE_C)
	$$(@:.ok=) $$(@D)/gametab_test.d
	@touch $$@
endef
$(foreach f,$(FLAVOURS),$(eval $(call GAMETAB_TEST,$(f))))

# the generated file decoded again: its records as the game reads them, and current with switches.def (made
# again and compared when the generator's tools are on PATH)
# (VIPATCH_DIR=<VI-Patch tree> also decodes VI-Patch's own tab with the same reader; GRAPHICS_TITLES_JSON=<the report's
# graphics-titles.json> checks games/gta6/graphics_titles.py against it)
$(BUILD)/host/gametab_gen_test.ok: tests/host/gametab_gen_test.py tools/gen_gametab.py games/gta6/gametab_gen.c \
                                   games/gta6/gametab.py games/gta6/gametab_vipatch.py games/gta6/gametab_caves.S \
                                   games/gta6/graphics_titles.py docs/GRAPHICS_TITLES.md \
                                   games/gta6/patches_gen.c games/gta6/patches_vipatch.c switches/switches.def
	@mkdir -p $(@D)
	$(PY) tests/host/gametab_gen_test.py switches/switches.def games/gta6 games/gta6/gametab_gen.c
	@touch $@

# games/gta6/gametab_gen.c again (needs clang, ld.lld, llvm-objcopy, llvm-nm); the file is kept in this tree
gen-gametab:
	$(PY) tools/gen_gametab.py switches/switches.def games/gta6 games/gta6/gametab_gen.c

# the loader's extras: hitches.txt, the presets, the report bundle (its zip checked again by Python's zipfile).
# The test writes its files into $(BUILD)/<flavour>/host/extras and replaces them on each run
define EXTRAS_TEST
$(BUILD)/$(1)/host/extras_test.ok: tests/host/extras_test.c $(EXTRAS_C) $(wildcard loader/*.h) common/ng_hitch.h $(SWITCH_SRC)
	@mkdir -p $$(@D)/extras
	$(HOSTCC) -O1 -g $(WARN) $(DEF_$(1)) -o $$(@:.ok=) tests/host/extras_test.c $(EXTRAS_C) $(COMMON_C)
	$$(@:.ok=) $$(@D)/extras
	$(PY) -c "import sys, zipfile; z = zipfile.ZipFile(sys.argv[1]); n = z.namelist(); assert z.testzip() is None and n == ['report.txt', 'status.txt', 'settings.txt', 'hitches.txt', 'hitches-prev.txt', 'status-prev.txt', 'blackbox.txt', 'sensors.txt', 'timeline.txt'], n; print('ok report.zip', len(n), 'files')" $$(@D)/extras/report.zip
	@touch $$@
endef
$(foreach f,$(FLAVOURS),$(eval $(call EXTRAS_TEST,$(f))))

# the resident loader's life (loader/life.c): one loader, the starts left alone, the skip, the notifications, against a
# stand-in system. The test writes its files into $(BUILD)/<flavour>/host/life and replaces them on each run
define LIFE_TEST
$(BUILD)/$(1)/host/life_test.ok: tests/host/life_test.c $(LIFE_C) loader/life.h loader/inject.h games/gta6/game.c \
                                 loader/preset.c loader/preset.h $(wildcard common/*.h) $(SWITCH_SRC)
	@mkdir -p $$(@D)/life
	$(HOSTCC) -O1 -g $(WARN) $(DEF_$(1)) -o $$(@:.ok=) tests/host/life_test.c $(LIFE_C) loader/preset.c games/gta6/game.c \
	    $(COMMON_C)
	$$(@:.ok=) $$(@D)/life
	@touch $$@
endef
$(foreach f,$(FLAVOURS),$(eval $(call LIFE_TEST,$(f))))

# games/gta6/patches_gen.c again from ps5-mvfg's tree (SWORD_DIR = its main); the file is kept in this tree
gen-patches:
	@test -n "$(SWORD_DIR)" || { echo "set SWORD_DIR (ps5-mvfg's tree)"; exit 1; }
	$(PY) tools/gen_patches.py $(SWORD_DIR)/native/one/game_patches.h $(SWORD_DIR)/patches/PPSA38500.xml \
	    games/gta6/patches_gen.c tools/patch_sites.txt $(if $(wildcard games/gta6/patch_stock.txt),--stock games/gta6/patch_stock.txt)

# games/gta6/patches_vipatch.c again from VI-Patch's tree (VIPATCH_SRC = its src/) and a memory dump of the game
# version (DUMP_DIR: code_0.bin, data_8f6c000.bin, bss_e7c5000.bin), which every line's shipped bytes are checked
# against; the file is kept in this tree
gen-vipatch:
	@test -n "$(VIPATCH_SRC)" -a -n "$(DUMP_DIR)" || { echo "set VIPATCH_SRC (VI-Patch's src/) and DUMP_DIR"; exit 1; }
	$(PY) tools/gen_vipatch.py $(VIPATCH_SRC) games/gta6/patches_gen.c $(DUMP_DIR) games/gta6/patches_vipatch.c

# --- shaders ---
# PSBC_DIR = the built opengnm-psbc tree (docs/TOOLCHAIN.md): it holds libpsbc.a and libpsbc/psbc_compile.h
NGSC := $(BUILD)/host/ngsc
# the compiler library is built with gcc and g++; link the tool with the same family
NGSC_CC ?= gcc
ngsc: $(NGSC)
$(NGSC): tools/ngsc.c common/ng_shader_file.h
	@test -n "$(PSBC_DIR)" || { echo "set PSBC_DIR (the built opengnm-psbc tree, docs/TOOLCHAIN.md)"; exit 1; }
	@mkdir -p $(@D)
	$(NGSC_CC) -O1 -g $(WARN) -I$(PSBC_DIR)/libpsbc -o $@ tools/ngsc.c $(PSBC_DIR)/libpsbc.a -lstdc++ -lm -pthread

SHADER_SRC := $(wildcard shaders/*/* shaders/common/*) tools/build_shaders.sh
shaders: $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/shaders/.ok)
# without PSBC_DIR: the same three compilers as FGNG ships them in WebAssembly (docs/builder/compilers), run by node, one
# rule for each flavour (GNU Make 3.81, macOS's, has no grouped targets)
ifeq ($(PSBC_DIR),)
define WASM_SHADERS
$(BUILD)/$(1)/shaders/.ok: $(SHADER_SRC) tools/mac/build_shaders.js $(BUILD)/$(1)/gen/ng_switches.glsl
	node tools/mac/build_shaders.js $(BUILD) $(1)
endef
$(foreach f,$(FLAVOURS),$(eval $(call WASM_SHADERS,$(f))))
else
$(foreach f,$(FLAVOURS),$(BUILD)/$(f)/shaders/.ok) &: $(SHADER_SRC) $(NGSC) $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/gen/ng_switches.glsl)
	NGSC=$(NGSC) tools/build_shaders.sh $(BUILD)
	@touch $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/shaders/.ok)
endif

# FSR3's UI motion (shaders/fsr3/uimotion.comp, both halves) and its resolve (shaders/fsr3/fi_resolve.comp) on the PC,
# by tools/glsl2cpp.py as above: the tiles of a scene with a still HUD and moving prompts, and the added frames the
# resolve draws from them
$(BUILD)/host/fsr3_uimo_test.ok: tests/host/fsr3_uimo_test.cpp tests/host/glsl.hpp tools/glsl2cpp.py shaders/fsr3/uimotion.comp \
                                 shaders/fsr3/fi_resolve.comp shaders/fsr3/fsr3_block.glsl shaders/fsr3/fsr3_mvc.glsl \
                                 shaders/common/ng_ui.glsl core/ui.c core/fsr3.c
	@mkdir -p $(BUILD)/host/fsr3
	@set -e; for n in 0 1; do \
	    $(PY) tools/glsl2cpp.py shaders/fsr3/uimotion.comp pass_uimo$$n $(BUILD)/host/fsr3/uimo$$n.cpp -DHALF=$$n; \
	    $(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -w -Itests/host -c -o $(BUILD)/host/fsr3/uimo$$n.o $(BUILD)/host/fsr3/uimo$$n.cpp; \
	done
	$(PY) tools/glsl2cpp.py shaders/fsr3/fi_resolve.comp pass_resolve $(BUILD)/host/fsr3/resolve.cpp -DHW_HDR=1
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -w -Itests/host -c -o $(BUILD)/host/fsr3/resolve.o $(BUILD)/host/fsr3/resolve.cpp
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -g $(WARN) -Itests/host -o $(@:.ok=) tests/host/fsr3_uimo_test.cpp \
	    $(BUILD)/host/fsr3/uimo0.o $(BUILD)/host/fsr3/uimo1.o $(BUILD)/host/fsr3/resolve.o
	$(@:.ok=) shaders/fsr3/uimotion.comp shaders/fsr3/fi_resolve.comp shaders/common/ng_ui.glsl core/ui.c core/fsr3.c
	@touch $@

# FSR3's resolve on issue #7's scene (tests/host/chase_scene.hpp), as the release build and as the debug build compile
# it: the debug build's picture is the release build's, and debug view 19 is that picture tinted. The scene's counts
# are printed by `$(BUILD)/host/fsr3_shadow_test shaders/fsr3/fi_resolve.comp core/fsr3.c scene` (about half a minute)
$(BUILD)/host/fsr3_shadow_test.ok: tests/host/fsr3_shadow_test.cpp tests/host/glsl.hpp tests/host/chase_scene.hpp tools/glsl2cpp.py \
                                   shaders/fsr3/fi_resolve.comp shaders/fsr3/fsr3_block.glsl shaders/fsr3/fsr3_mvc.glsl core/fsr3.c
	@mkdir -p $(BUILD)/host/fsr3
	$(PY) tools/glsl2cpp.py shaders/fsr3/fi_resolve.comp pass_resolve $(BUILD)/host/fsr3/shadow_resolve.cpp -DHW_HDR=1
	$(PY) tools/glsl2cpp.py shaders/fsr3/fi_resolve.comp pass_resolve_dbg $(BUILD)/host/fsr3/shadow_resolve_dbg.cpp -DHW_HDR=1 -DNG_DEBUG_BUILD=1
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -w -Itests/host -c -o $(BUILD)/host/fsr3/shadow_resolve.o $(BUILD)/host/fsr3/shadow_resolve.cpp
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -w -Itests/host -c -o $(BUILD)/host/fsr3/shadow_resolve_dbg.o $(BUILD)/host/fsr3/shadow_resolve_dbg.cpp
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -g $(WARN) -Itests/host -o $(@:.ok=) tests/host/fsr3_shadow_test.cpp \
	    $(BUILD)/host/fsr3/shadow_resolve.o $(BUILD)/host/fsr3/shadow_resolve_dbg.o
	$(@:.ok=) shaders/fsr3/fi_resolve.comp core/fsr3.c
	@touch $@

# --- the stub and the core (code that runs inside the game) ---
# Freestanding, flat, no imports. Built with the host clang for a bare x86-64 target.
BLOB_CC    ?= clang
BLOB_FLAGS := --target=x86_64-unknown-none-elf -O2 -ffreestanding -fno-builtin -fno-stack-protector \
              -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-jump-tables $(WARN)
.DELETE_ON_ERROR:
STUB_MAX   := 0x800
REGSTUB_MAX := 0x600
APPLYSTUB_MAX := 0x300
SIZESTUB_MAX := 0x100
PADSTUB_MAX := 0x80
CORE_C     := core/entry.c core/util.c core/probe.c core/show.c core/tests.c core/counter.c core/capture.c \
              core/motion.c core/post.c core/ui.c gpu/ng_gpu_words.c common/ng_switch.c core/scene.c core/hdr.c core/fsr3.c \
              core/text.c core/textgrid.c core/textinfo.c core/hitch.c core/antilag.c core/fx.c core/pace.c
# FSR3's shaders in the core (core/blobs_fsr3.S): -DNG_FSR3_<NAME>=<its .ngs> for one flavour. In the order of
# core/fsr3.c's S_*: tools/check_blob.py room places their code as shaders_fit does
FSR3_BLOBS := luma down search scale of_clear of_scatter of_resolve prep skeys swrite down4 resolve clear up hud0 hud1 \
              uimo0 uimo1
fsr3_blob_defs = $(foreach p,$(FSR3_BLOBS),-DNG_FSR3_$(shell echo $(p) | tr a-z A-Z)='"$(BUILD)/$(1)/shaders/fsr3/$(p).ngs"')

core: $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/core/stub.bin $(BUILD)/$(f)/core/regstub.bin $(BUILD)/$(f)/core/applystub.bin \
      $(BUILD)/$(f)/core/sizestub.bin $(BUILD)/$(f)/core/padstub.bin $(BUILD)/$(f)/core/core.img)

define CORE
$(BUILD)/$(1)/core/stub.bin: core/stub.c core/stub.ld $(wildcard common/*.h) switches/switches.def tools/check_blob.py
	@mkdir -p $$(@D)
	$(BLOB_CC) $(BLOB_FLAGS) $(DEF_$(1)) -fPIC -mno-red-zone -mgeneral-regs-only -c core/stub.c -o $$(@D)/stub.o
	ld.lld -T core/stub.ld -e ng_stub_flip -o $$(@D)/stub.elf $$(@D)/stub.o
	llvm-objcopy -O binary $$(@D)/stub.elf $$@
	$(PY) tools/check_blob.py stub $$(@D)/stub.elf $$@ $(STUB_MAX)

$(BUILD)/$(1)/core/regstub.bin: core/regstub.c core/stub.ld common/ng_launch.h tools/check_blob.py
	@mkdir -p $$(@D)
	$(BLOB_CC) $(BLOB_FLAGS) $(DEF_$(1)) -fPIC -mno-red-zone -mgeneral-regs-only -Os -c core/regstub.c -o $$(@D)/regstub.o
	ld.lld -T core/stub.ld -e ng_regstub -o $$(@D)/regstub.elf $$(@D)/regstub.o
	llvm-objcopy -O binary $$(@D)/regstub.elf $$@
	$(PY) tools/check_blob.py stub $$(@D)/regstub.elf $$@ $(REGSTUB_MAX) 0x5a5a474e3247525a

$(BUILD)/$(1)/core/applystub.bin: core/applystub.c core/stub.ld common/ng_apply.h tools/check_blob.py
	@mkdir -p $$(@D)
	$(BLOB_CC) $(BLOB_FLAGS) $(DEF_$(1)) -fPIC -mno-red-zone -mgeneral-regs-only -Os -c core/applystub.c -o $$(@D)/applystub.o
	ld.lld -T core/stub.ld -e ng_applystub -o $$(@D)/applystub.elf $$(@D)/applystub.o
	llvm-objcopy -O binary $$(@D)/applystub.elf $$@
	$(PY) tools/check_blob.py stub $$(@D)/applystub.elf $$@ $(APPLYSTUB_MAX) 0x5a5a474e3341505a

$(BUILD)/$(1)/core/padstub.bin: core/padstub.c core/stub.ld common/ng_pad.h tools/check_blob.py
	@mkdir -p $$(@D)
	$(BLOB_CC) $(BLOB_FLAGS) $(DEF_$(1)) -fPIC -mno-red-zone -mgeneral-regs-only -Os -c core/padstub.c -o $$(@D)/padstub.o
	ld.lld -T core/stub.ld -e ng_padstub -o $$(@D)/padstub.elf $$(@D)/padstub.o
	llvm-objcopy -O binary $$(@D)/padstub.elf $$@
	$(PY) tools/check_blob.py stub $$(@D)/padstub.elf $$@ $(PADSTUB_MAX) 0x5a5a474e3344505a

$(BUILD)/$(1)/host/pad_test.ok: tests/host/pad_test.c $(BUILD)/$(1)/core/padstub.bin common/ng_pad.h
	@mkdir -p $$(@D)
	$(HOSTCC) -O1 -g $(WARN) -pthread -o $$(@:.ok=) tests/host/pad_test.c
	$$(@:.ok=) $(BUILD)/$(1)/core/padstub.bin
	@touch $$@

$(BUILD)/$(1)/core/sizestub.bin: core/sizestub.c core/stub.ld $(wildcard common/*.h) tools/check_blob.py
	@mkdir -p $$(@D)
	$(BLOB_CC) $(BLOB_FLAGS) $(DEF_$(1)) -fPIC -mno-red-zone -mgeneral-regs-only -Os -c core/sizestub.c -o $$(@D)/sizestub.o
	ld.lld -T core/stub.ld -e ng_sizestub -o $$(@D)/sizestub.elf $$(@D)/sizestub.o
	llvm-objcopy -O binary $$(@D)/sizestub.elf $$@
	$(PY) tools/check_blob.py stub $$(@D)/sizestub.elf $$@ $(SIZESTUB_MAX) 0x5a5a474e5a49535a

$(BUILD)/$(1)/host/apply_test.ok: tests/host/apply_test.c $(BUILD)/$(1)/core/applystub.bin common/ng_apply.h
	@mkdir -p $$(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $$(@:.ok=) tests/host/apply_test.c
	$$(@:.ok=) $(BUILD)/$(1)/core/applystub.bin
	@touch $$@

# the live render and output (loader/live.c) against a stand-in game in memory, with the size blob (core/sizestub.c)
# run from a page that can be executed but not read
$(BUILD)/$(1)/host/live_test.ok: tests/host/live_test.c loader/live.c loader/live.h loader/reset.c loader/preset.c $(BUILD)/$(1)/core/sizestub.bin \
                                 $(BUILD)/$(1)/core/applystub.bin games/gta6/game.c $(wildcard common/*.h) $(SWITCH_SRC)
	@mkdir -p $$(@D)/live
	$(HOSTCC) -O1 -g $(WARN) $(DEF_$(1)) -o $$(@:.ok=) tests/host/live_test.c loader/live.c loader/reset.c loader/preset.c games/gta6/game.c \
	    $(COMMON_C)
	$$(@:.ok=) $(BUILD)/$(1)/core/sizestub.bin $(BUILD)/$(1)/core/applystub.bin $$(@D)/live
	@touch $$@

$(BUILD)/$(1)/host/launch_test.ok: tests/host/launch_test.c $(BUILD)/$(1)/core/regstub.bin common/ng_launch.h
	@mkdir -p $$(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $$(@:.ok=) tests/host/launch_test.c
	$$(@:.ok=) $(BUILD)/$(1)/core/regstub.bin
	@touch $$@

$(BUILD)/$(1)/core/core.img: $(CORE_C) core/blobs.S core/blobs_fsr3.S core/core.ld $(wildcard core/*.h common/*.h gpu/*.h) switches/switches.def \
                             tools/check_blob.py $(BUILD)/$(1)/shaders/.ok $(BUILD)/text_font.bin $(BUILD)/text_sunset.bin $(CARD_GLYPHS)
	@mkdir -p $$(@D)
	for f in $(CORE_C); do $(BLOB_CC) $(BLOB_FLAGS) $(DEF_$(1)) -fPIE -fvisibility=hidden -c $$$$f \
	    -o $$(@D)/$$$$(basename $$$$f .c).o || exit 1; done
	$(BLOB_CC) $(BLOB_FLAGS) $(DEF_$(1)) -fPIE -DNG_PROBE_VIEW='"$(BUILD)/$(1)/shaders/probe/view.ngs"' -DNG_POST_SHARPEN='"$(BUILD)/$(1)/shaders/post/sharpen.ngs"' -DNG_MOTION_RESOLVE='"$(BUILD)/$(1)/shaders/motion/resolve.ngs"' -DNG_MOTION_SNAP='"$(BUILD)/$(1)/shaders/motion/snap.ngs"' -DNG_MOTION_CLEAR='"$(BUILD)/$(1)/shaders/motion/clear.ngs"' -DNG_MOTION_PREP='"$(BUILD)/$(1)/shaders/motion/prep.ngs"' -DNG_MOTION_KEYS='"$(BUILD)/$(1)/shaders/motion/keys.ngs"' -DNG_MOTION_WRITE='"$(BUILD)/$(1)/shaders/motion/write.ngs"' -DNG_MOTION_DOWN='"$(BUILD)/$(1)/shaders/motion/down.ngs"' -DNG_MOTION_UP='"$(BUILD)/$(1)/shaders/motion/up.ngs"' -DNG_MOTION_HOLES='"$(BUILD)/$(1)/shaders/motion/holes.ngs"' -DNG_MOTION_GUARD_REF='"$(BUILD)/$(1)/shaders/motion/guard_ref.ngs"' -DNG_MOTION_GUARD_MASK='"$(BUILD)/$(1)/shaders/motion/guard_mask.ngs"' -DNG_MOTION_GUARD_GROW='"$(BUILD)/$(1)/shaders/motion/guard_grow.ngs"' -DNG_MOTION_GUARD_REC='"$(BUILD)/$(1)/shaders/motion/guard_rec.ngs"' -DNG_MOTION_GUARD_APPLY='"$(BUILD)/$(1)/shaders/motion/guard_apply.ngs"' -DNG_PROBE_FILL='"$(BUILD)/$(1)/shaders/probe/fill.ngs"' \
	    -DNG_PROBE_COPY='"$(BUILD)/$(1)/shaders/probe/copy.ngs"' \
	    -DNG_PROBE_BLEND='"$(BUILD)/$(1)/shaders/probe/blend.ngs"' \
	    -DNG_MOTION_UI_MASK='"$(BUILD)/$(1)/shaders/motion/ui_mask.ngs"' \
	    -DNG_MOTION_UI_CHECK='"$(BUILD)/$(1)/shaders/motion/ui_check.ngs"' \
	    -DNG_MOTION_UI_HUD0='"$(BUILD)/$(1)/shaders/motion/ui_hud0.ngs"' \
	    -DNG_MOTION_UI_HUD1='"$(BUILD)/$(1)/shaders/motion/ui_hud1.ngs"' \
	    -DNG_MOTION_UI_MOTION0='"$(BUILD)/$(1)/shaders/motion/ui_motion0.ngs"' \
	    -DNG_MOTION_UI_MOTION1='"$(BUILD)/$(1)/shaders/motion/ui_motion1.ngs"' \
	    -DNG_PROBE_OVERLAY='"$(BUILD)/$(1)/shaders/probe/overlay.ngs"' $(call fsr3_blob_defs,$(1)) \
	    -DNG_MOTION_RESOLVE_HDR='"$(BUILD)/$(1)/shaders/motion/resolve_hdr.ngs"' \
	    -DNG_POST_SHARPEN_HDR='"$(BUILD)/$(1)/shaders/post/sharpen_hdr.ngs"' \
	    -DNG_PROBE_OVERLAY_HDR='"$(BUILD)/$(1)/shaders/probe/overlay_hdr.ngs"' \
	    -DNG_TEXT_TEXT='"$(BUILD)/$(1)/shaders/text/text.ngs"' -DNG_TEXT_TEXT_HDR='"$(BUILD)/$(1)/shaders/text/text_hdr.ngs"' \
	    -DNG_TEXT_FONT='"$(BUILD)/text_font.bin"' -DNG_TEXT_PICTURE='"$(BUILD)/text_sunset.bin"' \
	    -DNG_TEXT_CARD='"$(CARD_GLYPHS)"' -c core/blobs.S -o $$(@D)/blobs.o
	ld.lld -pie --no-dynamic-linker -z norelro -z notext --apply-dynamic-relocs -e ng_core_entry -T core/core.ld \
	    -o $$(@D)/core.elf $$(patsubst %.c,$$(@D)/%.o,$$(notdir $(CORE_C))) $$(@D)/blobs.o
	llvm-objcopy -O binary $$(@D)/core.elf $$(@D)/core.whole
	$(PY) tools/check_blob.py cut $$(@D)/core.whole $$@
	$(PY) tools/check_blob.py core $$(@D)/core.elf $$@
	$(PY) tools/check_blob.py room core/core.h OFF_FSR3_CODE OFF_FSR3 0x100 FSR3_TABLE_STEP \
	    $(foreach p,$(FSR3_BLOBS),$(BUILD)/$(1)/shaders/fsr3/$(p).ngs)

$(BUILD)/$(1)/host/inject_test.ok: tests/host/inject_test.c $(wildcard tests/host/*.h) $(BUILD)/$(1)/core/stub.bin $(BUILD)/$(1)/core/core.img loader/uiscan.c \
                                   gpu/ng_gpu_words.c $(GAMES_C) $(wildcard loader/*.h common/*.h gpu/*.h games/*.h)
	@mkdir -p $$(@D)
	$(HOSTCC) -O1 -g $(WARN) -o $$(@:.ok=) tests/host/inject_test.c gpu/ng_gpu_words.c loader/uiscan.c $(GAMES_C)
	$$(@:.ok=) $(BUILD)/$(1)/core/stub.bin $(BUILD)/$(1)/core/core.img
	@touch $$@
endef
$(foreach f,$(FLAVOURS),$(eval $(call CORE,$(f))))

# the stub and the core run on the PC against a stand-in game and GPU (needs the shader tools, so not in `test`)
test-inject: $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/host/inject_test.ok $(BUILD)/$(f)/host/launch_test.ok $(BUILD)/$(f)/host/apply_test.ok \
             $(BUILD)/$(f)/host/pad_test.ok $(BUILD)/$(f)/host/live_test.ok)

# --- the loader (payload ELF) ---
loader: $(foreach f,$(FLAVOURS),$(BUILD)/$(f)/ps5-fg-ng.elf)

define LOADER
$(BUILD)/$(1)/ps5-fg-ng.elf: $(LOADER_C) $(wildcard loader/*.h common/*.h) switches/switches.def \
                             $(BUILD)/$(1)/core/stub.bin $(BUILD)/$(1)/core/regstub.bin $(BUILD)/$(1)/core/applystub.bin \
                             $(BUILD)/$(1)/core/sizestub.bin $(BUILD)/$(1)/core/padstub.bin $(BUILD)/$(1)/core/core.img tools/bin2c.py \
                             $(PAUSE_IMAGE_C) $(BUILD)/$(1)/gen/webui_bin.c $(CARD_LICENCE)
	@test -n "$$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	@mkdir -p $$(@D)
	$(PY) tools/bin2c.py ng_stub_bin $(BUILD)/$(1)/core/stub.bin $$(@D)/gen/stub_bin.c
	$(PY) tools/bin2c.py ng_regstub_bin $(BUILD)/$(1)/core/regstub.bin $$(@D)/gen/regstub_bin.c
	$(PY) tools/bin2c.py ng_applystub_bin $(BUILD)/$(1)/core/applystub.bin $$(@D)/gen/applystub_bin.c
	$(PY) tools/bin2c.py ng_sizestub_bin $(BUILD)/$(1)/core/sizestub.bin $$(@D)/gen/sizestub_bin.c
	$(PY) tools/bin2c.py ng_padstub_bin $(BUILD)/$(1)/core/padstub.bin $$(@D)/gen/padstub_bin.c
	$(PY) tools/bin2c.py ng_core_img $(BUILD)/$(1)/core/core.img $$(@D)/gen/core_img.c
	$(PY) tools/bin2c.py ng_card_licence $(CARD_LICENCE) $$(@D)/gen/card_licence.c
	$$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -Os -ffunction-sections -fdata-sections -Wl,--gc-sections \
	    $(DEF_$(1)) -DNG_SWITCH_TEXT -o $$@ $(LOADER_C) $$(@D)/gen/stub_bin.c $$(@D)/gen/regstub_bin.c $$(@D)/gen/applystub_bin.c $$(@D)/gen/sizestub_bin.c $$(@D)/gen/padstub_bin.c \
	    $$(@D)/gen/core_img.c $$(@D)/gen/card_licence.c $(PAUSE_IMAGE_C) $$(@D)/gen/webui_bin.c 2> $$@.log; rc=$$$$?; \
	    grep -v 'no version information' $$@.log; rm -f $$@.log; exit $$$$rc
	@test -s $$@ || { echo "BUILD FAILED: $$@"; exit 1; }
	@echo "$$@ $$$$(wc -c < $$@ | tr -d " ") bytes"
endef
$(foreach f,$(FLAVOURS),$(eval $(call LOADER,$(f))))

# --- the read-only probe of the game's data (sonda): no write, no stop, no read of the game's code ---
sonda: $(BUILD)/sonda/sonda.elf

$(BUILD)/sonda/sonda.elf: sonda/ps5.c sonda/comun_ps5.h sonda/informe.c sonda/informe.h sonda/posiciones.h $(BUILD)/host/sonda_test.ok
	@test -n "$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	@mkdir -p $(@D)
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -std=gnu11 -O2 -o $@ sonda/ps5.c sonda/informe.c

$(BUILD)/host/sonda_test.ok: tests/host/sonda_test.c sonda/informe.c sonda/informe.h sonda/posiciones.h
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all $(WARN) -o $(@:.ok=) \
	    tests/host/sonda_test.c sonda/informe.c
	$(@:.ok=)
	@touch $@

# --- the launch test (arranque): GTA VI started with 256 MiB less in its video pool; no frames are made. The piece is
# built by the rules of the core's blobs ---
arranque: $(BUILD)/arranque/arranque.elf

$(BUILD)/arranque/pieza.bin: arranque/pieza.c arranque/bloque.h core/stub.ld tools/check_blob.py
	@mkdir -p $(@D)
	$(BLOB_CC) $(BLOB_FLAGS) -fPIC -mno-red-zone -mgeneral-regs-only -Os -c arranque/pieza.c -o $(@D)/pieza.o
	ld.lld -T core/stub.ld -e arr_pieza -o $(@D)/pieza.elf $(@D)/pieza.o
	llvm-objcopy -O binary $(@D)/pieza.elf $@
	$(PY) tools/check_blob.py stub $(@D)/pieza.elf $@ 0x400 0x5a5a41525247415a

$(BUILD)/arranque/pieza_bin.c: $(BUILD)/arranque/pieza.bin tools/bin2c.py
	$(PY) tools/bin2c.py arr_pieza_bin $< $@

$(BUILD)/arranque/arranque.elf: arranque/ps5.c arranque/arranque.c arranque/arranque.h arranque/bloque.h arranque/sistema.h arranque/consola.h sonda/posiciones.h \
                                sonda/comun_ps5.h loader/access.h loader/hold.h $(BUILD)/arranque/pieza_bin.c \
                                $(BUILD)/host/arranque_test.ok
	@test -n "$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -std=gnu11 -O2 -o $@ arranque/ps5.c arranque/arranque.c \
	    $(BUILD)/arranque/pieza_bin.c

$(BUILD)/host/arranque_test.ok: tests/host/arranque_test.c arranque/arranque.c arranque/arranque.h arranque/bloque.h \
                                arranque/sistema.h arranque/pieza.c sonda/posiciones.h
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=all $(WARN) -DARR_EN_EL_MAC \
	    -o $(@:.ok=) tests/host/arranque_test.c arranque/arranque.c arranque/pieza.c
	$(@:.ok=)
	@touch $@

# --- la lectura de imagenes (lectura/): anota como describe el juego su color, profundidad y movimiento. No genera nada
LECTURA_H := $(wildcard lectura/*.h) arranque/sistema.h sonda/posiciones.h

lectura: $(BUILD)/lectura/lectura.elf

$(BUILD)/lectura/pieza.bin: lectura/pieza.c lectura/bloque.h core/stub.ld tools/check_blob.py
	@mkdir -p $(@D)
	$(BLOB_CC) $(BLOB_FLAGS) -fPIC -mno-red-zone -mgeneral-regs-only -Os -c lectura/pieza.c -o $(@D)/pieza.o
	ld.lld -T core/stub.ld -e lec_pieza -o $(@D)/pieza.elf $(@D)/pieza.o
	llvm-objcopy -O binary $(@D)/pieza.elf $@
	$(PY) tools/check_blob.py stub $(@D)/pieza.elf $@ 0x340 0x5a5a4543544c415a

$(BUILD)/lectura/pieza_bin.c: $(BUILD)/lectura/pieza.bin tools/bin2c.py
	$(PY) tools/bin2c.py lec_pieza_bin $< $@

$(BUILD)/lectura/lectura.elf: lectura/ps5.c lectura/lectura.c lectura/engancha.c $(LECTURA_H) arranque/consola.h sonda/comun_ps5.h \
                              loader/access.h loader/hold.h $(BUILD)/lectura/pieza_bin.c $(BUILD)/host/lectura_test.ok
	@test -n "$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -std=gnu11 -O2 -o $@ lectura/ps5.c lectura/lectura.c lectura/engancha.c \
	    $(BUILD)/lectura/pieza_bin.c

$(BUILD)/host/lectura_hilos_test.ok: tests/host/lectura_hilos_test.c lectura/lectura.c lectura/pieza.c $(LECTURA_H)
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O2 $(WARN) -Wno-unused-function -DLEC_EN_EL_MAC -o $(@:.ok=) tests/host/lectura_hilos_test.c lectura/pieza.c
	$(@:.ok=)
	@touch $@

$(BUILD)/host/lectura_test.ok: tests/host/lectura_test.c lectura/lectura.c lectura/engancha.c lectura/pieza.c $(LECTURA_H)
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=all $(WARN) -DLEC_EN_EL_MAC \
	    -o $(@:.ok=) tests/host/lectura_test.c lectura/lectura.c lectura/engancha.c lectura/pieza.c
	$(@:.ok=)
	@touch $@

# --- la pieza unica de FGNG para 30 -> 60 (compacto/): lo que tiene que caber en el hueco del juego. Ningun programa la usa
# todavia. Tiene que medir menos que el hueco del codigo de la 01.003.000 (1.876 bytes) con sus margenes, aunque vaya en
# la cola de datos
COMPACTO_MAX := 0x600
compacto: $(BUILD)/compacto/lanza.bin

$(BUILD)/compacto/lanza.bin: compacto/lanza.c compacto/bloque.h common/ng_launch.h core/stub.ld tools/check_blob.py
	@mkdir -p $(@D)
	$(BLOB_CC) $(BLOB_FLAGS) -fPIC -mno-red-zone -mgeneral-regs-only -Oz -march=znver2 -c compacto/lanza.c -o $(@D)/lanza.o
	ld.lld -T core/stub.ld -e cp_entradas -o $(@D)/lanza.elf $(@D)/lanza.o
	llvm-objcopy -O binary $(@D)/lanza.elf $@
	$(PY) tools/check_blob.py compact $(@D)/lanza.elf $@ $(COMPACTO_MAX) 0x5a5a4f544341505a

# la de FGNG, para compararlas en este ordenador: su unica linea de ensamblador (la direccion del bloque) cambiada
$(BUILD)/compacto/regstub_pc.c: core/regstub.c
	@mkdir -p $(@D)
	sed -e 's|__asm__ volatile("movabsq $$0x5a5a474e3247525a, %0" : "=r"(p));|{ extern struct ng_launch *ng_bloque_de_prueba; p = (uint64_t)(uintptr_t)ng_bloque_de_prueba; }|' \
	    -e 's|"../common/|"common/|' -e 's|__attribute__((section(".text.entry"), used))||' $< > $@
	! grep -q __asm__ $@

$(BUILD)/host/compacto_test.ok: tests/host/compacto_test.c compacto/lanza.c compacto/bloque.h $(BUILD)/compacto/regstub_pc.c common/ng_launch.h
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=all $(WARN) -DCP_EN_EL_MAC -I. \
	    -o $(@:.ok=) tests/host/compacto_test.c compacto/lanza.c $(BUILD)/compacto/regstub_pc.c
	$(@:.ok=)
	@touch $@

$(BUILD)/host/compacto_prototipo_test.ok: tests/host/compacto_prototipo_test.cpp compacto/lanza.c compacto/bloque.h $(BUILD)/host/prototipo_consola_test.ok
	$(HOSTCC) -std=gnu11 -O1 -g $(WARN) -DCP_EN_EL_MAC -c -o $(BUILD)/host/consola/lanza.o compacto/lanza.c
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O1 -g $(WARN) -Itests/host -o $(@:.ok=) tests/host/compacto_prototipo_test.cpp \
	    prototipo/mac/consola_falsa.cpp $(BUILD)/host/consola/lanza.o $(foreach f,$(PROTO_FAKE_C),$(BUILD)/host/consola/$(notdir $(f:.c=.o))) \
	    $(foreach p,$(PROTO_HOST),$(BUILD)/host/prototipo/$(firstword $(subst :, ,$(p))).o)
	$(@:.ok=) $(BUILD)/release/shaders
	@touch $@

# --- the prototype for the console (prototipo/ps5): its own process and scene, no game. Made with the payload SDK ---
PROTO_PS5_C := $(wildcard prototipo/ps5/*.c) prototipo/enlaces.c prototipo/cuenta.c prototipo/plan.c gpu/ng_gpu_words.c
PROTO_PS5_S := prototipo/color prototipo/vectores motion/snap motion/prep motion/clear motion/keys motion/write motion/down \
               motion/up motion/holes motion/resolve
PROTO_VERSION ?= 1

prototipo-ps5: $(BUILD)/prototipo-ps5/eboot.elf

$(BUILD)/prototipo-ps5/eboot.elf: $(PROTO_PS5_C) $(wildcard prototipo/*.h prototipo/ps5/*.h) gpu/ng_gpu.h common/ng_shader_file.h \
                                  $(BUILD)/release/shaders/.ok tools/bin2c.py
	@test -n "$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	@mkdir -p $(@D)/gen
	@set -e; for s in $(PROTO_PS5_S); do \
	    $(PY) tools/bin2c.py proto_$$(basename $$s) $(BUILD)/release/shaders/$$s.ngs $(@D)/gen/$$(basename $$s).c; done
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -std=gnu11 -O2 -ffp-contract=off -ffunction-sections -fdata-sections \
	    -Wl,--gc-sections -DPROTOTIPO_VERSION='"$(PROTO_VERSION)"' -o $@ $(PROTO_PS5_C) \
	    $(foreach s,$(PROTO_PS5_S),$(@D)/gen/$(notdir $(s)).c)
	@test -s $@ || { echo "BUILD FAILED: $@"; exit 1; }
	@echo "$@ $$(wc -c < $@ | tr -d " ") bytes"

# its pure parts on the PC, with the shader files the console's ELF carries
$(BUILD)/host/prototipo_ps5_test.ok: tests/host/prototipo_ps5_test.c prototipo/enlaces.c prototipo/cuenta.c prototipo/plan.c \
                                     $(wildcard prototipo/*.h) gpu/ng_gpu_words.c gpu/ng_gpu.h $(BUILD)/release/shaders/.ok
	@mkdir -p $(@D)
	$(HOSTCC) $(HOSTFP) -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all $(WARN) -o $(BUILD)/host/prototipo_ps5_test \
	    tests/host/prototipo_ps5_test.c prototipo/enlaces.c prototipo/cuenta.c prototipo/plan.c gpu/ng_gpu_words.c -lm
	$(BUILD)/host/prototipo_ps5_test $(BUILD)/release/shaders
	@touch $@

# the console prototype's own code on a stand-in console (prototipo/mac/consola_falsa.cpp): its command words run with the
# shaders as C++, its loop on a made-up 60 Hz screen
PROTO_FAKE := -Iprototipo/mac/x86 -Dmain=prototipo_main -Dusleep=falsa_usleep -Dpthread_create=falsa_thread -Dpthread_join=falsa_join
PROTO_FAKE_C := prototipo/ps5/gpu.c prototipo/ps5/pantalla.c prototipo/ps5/taller.c prototipo/ps5/principal.c prototipo/enlaces.c \
                prototipo/cuenta.c prototipo/plan.c gpu/ng_gpu_words.c

$(BUILD)/host/prototipo_consola_test.ok: tests/host/prototipo_consola_test.cpp $(wildcard prototipo/mac/consola_falsa.*) $(PROTO_FAKE_C) \
                                         $(wildcard prototipo/*.h prototipo/ps5/*.h prototipo/mac/x86/*.h) $(BUILD)/host/prototipo_test.ok \
                                         $(BUILD)/release/shaders/.ok
	@mkdir -p $(BUILD)/host/consola
	@set -e; for f in $(PROTO_FAKE_C); do \
	    $(HOSTCC) $(HOSTFP) -std=gnu11 -O1 -g $(WARN) $(PROTO_FAKE) -c -o $(BUILD)/host/consola/$$(basename $$f .c).o $$f; done
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O1 -g $(WARN) -Itests/host -o $(BUILD)/host/prototipo_consola_test tests/host/prototipo_consola_test.cpp \
	    prototipo/mac/consola_falsa.cpp $(foreach f,$(PROTO_FAKE_C),$(BUILD)/host/consola/$(notdir $(f:.c=.o))) \
	    $(foreach p,$(PROTO_HOST),$(BUILD)/host/prototipo/$(firstword $(subst :, ,$(p))).o)
	$(BUILD)/host/prototipo_consola_test $(BUILD)/release/shaders
	@touch $@

# when 30 to 60 stops being regular, for many made-up GPU times (prints CSV)
$(BUILD)/host/barrer: prototipo/mac/barrer.cpp $(BUILD)/host/prototipo_consola_test.ok
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O1 -g $(WARN) -Itests/host -o $@ prototipo/mac/barrer.cpp \
	    prototipo/mac/consola_falsa.cpp $(foreach f,$(PROTO_FAKE_C),$(BUILD)/host/consola/$(notdir $(f:.c=.o))) \
	    $(foreach p,$(PROTO_HOST),$(BUILD)/host/prototipo/$(firstword $(subst :, ,$(p))).o)

# the same program built as an application of its own: only its end differs (consola.h PROTOTIPO_APP)
$(BUILD)/host/prototipo_app_test.ok: tests/host/prototipo_app_test.cpp $(BUILD)/host/prototipo_consola_test.ok
	$(HOSTCC) $(HOSTFP) -std=gnu11 -O1 -g $(WARN) $(PROTO_FAKE) -DPROTOTIPO_APP -c -o $(BUILD)/host/consola/principal_app.o prototipo/ps5/principal.c
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O1 -g $(WARN) -Itests/host -o $(BUILD)/host/prototipo_app_test tests/host/prototipo_app_test.cpp \
	    prototipo/mac/consola_falsa.cpp $(BUILD)/host/consola/principal_app.o \
	    $(foreach f,$(filter-out %/principal.c,$(PROTO_FAKE_C)),$(BUILD)/host/consola/$(notdir $(f:.c=.o))) \
	    $(foreach p,$(PROTO_HOST),$(BUILD)/host/prototipo/$(firstword $(subst :, ,$(p))).o)
	$(BUILD)/host/prototipo_app_test $(BUILD)/release/shaders
	@touch $@

# --- el prototipo de 28 a 56 con VRR (prototipo/vrr): FGNG tal cual contra las pasadas optimizadas. El de 30 a 60 no cambia: lo suyo va
# detras de PROTOTIPO_VRR, y prototipo-ps5 sigue saliendo igual, byte a byte
VRR := $(BUILD)/vrr
VRR_NGS := $(VRR)/shaders/snap_medio.ngs $(VRR)/shaders/resolve_atajo.ngs $(VRR)/shaders/carga.ngs
VRR_H := $(wildcard prototipo/*.h prototipo/ps5/*.h prototipo/vrr/*.h) common/ng_pace.h gpu/ng_gpu.h common/ng_shader_file.h
VRR_C := prototipo/ps5/gpu.c prototipo/ps5/pantalla.c prototipo/ps5/taller.c $(wildcard prototipo/vrr/*.c) prototipo/enlaces.c prototipo/cuenta.c \
         prototipo/plan.c gpu/ng_gpu_words.c
VRR_VERSION ?= 4

$(VRR)/shaders/resolve_atajo.comp: tools/mac/pon_atajo.py shaders/motion/resolve.comp shaders/prototipo/atajo.glsl $(wildcard shaders/motion/*.glsl)
	$(PY) tools/mac/pon_atajo.py $@
$(VRR)/shaders/resolve_atajo.ngs: $(VRR)/shaders/resolve_atajo.comp tools/mac/un_shader.js $(wildcard shaders/common/*.glsl) $(BUILD)/release/gen/ng_switches.glsl
	node tools/mac/un_shader.js $< $(BUILD)/release/gen $@ -DATAJO=16.0
$(VRR)/shaders/snap_medio.ngs: shaders/prototipo/snap_medio.comp tools/mac/un_shader.js $(wildcard shaders/common/*.glsl) $(BUILD)/release/gen/ng_switches.glsl
	@mkdir -p $(@D)
	node tools/mac/un_shader.js $< $(BUILD)/release/gen $@
$(VRR)/shaders/carga.ngs: carga/carga.comp tools/mac/un_shader.js $(wildcard shaders/common/*.glsl) $(BUILD)/release/gen/ng_switches.glsl
	@mkdir -p $(@D)
	node tools/mac/un_shader.js $< $(BUILD)/release/gen $@

prototipo/vrr/cargas.h: tools/mac/saca_cargas.py tests/host/ritmo_traza.csv
	$(PY) tools/mac/saca_cargas.py > $@

# los shaders como arrays en C, para el ELF: los de FGNG y los tres de aqui (tools/empaqueta la aplicacion: herramientas/empaquetar_app_vrr.sh)
vrr-ps5: $(VRR)/gen/.ok
$(VRR)/gen/.ok: $(VRR_NGS) $(BUILD)/release/shaders/.ok tools/bin2c.py
	@mkdir -p $(@D)
	@set -e; for s in $(PROTO_PS5_S:%=$(BUILD)/release/shaders/%.ngs) $(VRR_NGS); do \
	    $(PY) tools/bin2c.py proto_$$(basename $$s .ngs) $$s $(@D)/$$(basename $$s .ngs).c; done
	@touch $@

# el programa de la consola sobre la consola de mentira, con los shaders optimizados tambien en C++
VRR_FAKE := $(foreach f,$(VRR_C),$(VRR)/host/$(notdir $(f:.c=.o)))
$(VRR)/host/.ok: $(VRR_C) $(VRR_H) $(wildcard prototipo/mac/consola_falsa.*) $(VRR_NGS) $(BUILD)/host/prototipo_test.ok
	@mkdir -p $(@D)
	$(PY) tools/glsl2cpp.py $(VRR)/shaders/resolve_atajo.comp pass_resolve_atajo $(@D)/resolve_atajo.cpp -DATAJO=16.0
	$(PY) tools/glsl2cpp.py shaders/prototipo/snap_medio.comp pass_snap_medio $(@D)/snap_medio.cpp
	@set -e; for n in resolve_atajo snap_medio; do $(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 -w -Itests/host -c -o $(@D)/paso_$$n.o $(@D)/$$n.cpp; done
	@set -e; for f in $(VRR_C); do \
	    $(HOSTCC) $(HOSTFP) -std=gnu11 -O1 -g $(WARN) -DPROTOTIPO_VRR $(PROTO_FAKE) -c -o $(@D)/$$(basename $$f .c).o $$f; done
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O1 -g $(WARN) -DPROTOTIPO_VRR -Itests/host -c -o $(@D)/consola_falsa.o prototipo/mac/consola_falsa.cpp
	@touch $@
VRR_LINK = $(VRR)/host/consola_falsa.o $(VRR_FAKE) $(VRR)/host/paso_resolve_atajo.o $(VRR)/host/paso_snap_medio.o \
           $(foreach p,$(PROTO_HOST),$(BUILD)/host/prototipo/$(firstword $(subst :, ,$(p))).o)

# cargas y costes de FGNG, en tres procesos; escribe el CSV que se le pide: make barrer-vrr CSV=...
$(VRR)/barrer_vrr: prototipo/mac/barrer_vrr.cpp $(VRR)/host/.ok
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O2 $(WARN) -DPROTOTIPO_VRR -Itests/host -o $@ $< $(VRR_LINK)
barrer-vrr: $(VRR)/barrer_vrr
	@test -n "$(CSV)" || { echo "falta CSV=archivo"; exit 1; }
	@for p in 0 1 2; do $< $(BUILD)/release/shaders $$p 3 > $(VRR)/barrido$$p.csv & eval "id_$$p=$$!"; done; for p in 0 1 2; do eval "wait \$$id_$$p" || exit 1; done
	@{ echo "origen,carga,ms_de_mas,ritmo,fgng_ms,siesta_ms,reales,interpolados,mostrados,paso_ms,desviacion_ms,p99_ms,maximo_ms,se_aparta_ms,se_aparta95_ms,repetidas,imagenes,desorden,reales_sin_ensenar,espera_ms,espera95_ms,gpu_ms,fallos"; \
	   cat $(VRR)/barrido[012].csv | LC_ALL=C sort -t, -k2,2 -k6,6n -k3,3n -k4,4 -k5,5n; } > $(CSV)

VRR_PARTES := imagen medida programa tropiezos rechazos faltas
$(BUILD)/host/prototipo_vrr_test.ok: tests/host/prototipo_vrr_test.cpp $(VRR)/host/.ok
	@mkdir -p $(foreach p,$(VRR_PARTES),$(VRR)/salida/$(p))
	$(HOSTCXX) $(HOSTFP) -std=gnu++20 -O1 -g $(WARN) -DPROTOTIPO_VRR -Itests/host -o $(BUILD)/host/prototipo_vrr_test tests/host/prototipo_vrr_test.cpp $(VRR_LINK)
	@for p in $(VRR_PARTES); do $(BUILD)/host/prototipo_vrr_test $(BUILD)/release/shaders $$p $(VRR)/salida/$$p > $(VRR)/salida/$$p.log 2>&1 & \
	    eval "id_$$p=$$!"; done; mal=0; for p in $(VRR_PARTES); do eval "wait \$$id_$$p" || mal=1; cat $(VRR)/salida/$$p.log; done; exit $$mal
	@touch $@

# --- release must not carry debug text ---
# every debug format string starts with NGDBG (common/ng_debug.h); debug switch names must be absent too
check-release: loader
	@if grep -c -a -E 'NGDBG|log_level|debug_view' $(BUILD)/release/ps5-fg-ng.elf >/dev/null; then \
	    echo "check-release FAILED: debug text inside the release loader"; exit 1; fi
	@grep -q -a NGDBG $(BUILD)/debug/ps5-fg-ng.elf || { echo "check-release FAILED: the debug loader has no debug text, the check is blind"; exit 1; }
	@if llvm-nm $(BUILD)/release/ps5-fg-ng.elf | grep -q -E ' ng_pause_(sunset|card|pink_x3)_'; then \
	    echo "check-release FAILED: the debug build's pause pictures inside the release loader (PAUSE_PICTURES)"; exit 1; fi
	@llvm-nm $(BUILD)/debug/ps5-fg-ng.elf | grep -q ' ng_pause_sunset_' || { echo "check-release FAILED: the debug loader has no sunset pause picture, the check is blind"; exit 1; }
	@grep -q -a 'UBUNTU FONT LICENCE Version 1.0' $(BUILD)/release/ps5-fg-ng.elf || { echo "check-release FAILED: the card glyphs' licence is not inside the release loader"; exit 1; }
	@echo "check-release ok"

clean:
	rm -rf $(BUILD)

# --- la medicion desde fuera (cronologia/): cuando esta abierta la lista de ordenes del juego. Solo lee: sin piezas, sin
# escrituras y sin parar el juego. No genera nada. El programa de la consola no puede llevar ninguna funcion que escriba en
# otro proceso o cambie sus permisos (tools/check_solo_lee.py)
CRONOLOGIA_C := cronologia/cronologia.c cronologia/busca.c cronologia/hilos.c cronologia/elige.c
CRONOLOGIA_H := $(wildcard cronologia/*.h) lectura/bloque.h sonda/posiciones.h

cronologia: $(BUILD)/cronologia/medicion.elf

$(BUILD)/cronologia/medicion.elf: cronologia/ps5.c $(CRONOLOGIA_C) $(CRONOLOGIA_H) sonda/comun_ps5.h tools/check_solo_lee.py \
                                  $(BUILD)/host/cronologia_test.ok $(BUILD)/host/presupuesto_test.ok
	@test -n "$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	@mkdir -p $(@D)
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -std=gnu11 -O2 -ffunction-sections -Wl,--gc-sections -o $@ cronologia/ps5.c $(CRONOLOGIA_C)
	$(PY) tools/check_solo_lee.py $@ cronologia

$(BUILD)/host/cronologia_test.ok: tests/host/cronologia_test.c $(CRONOLOGIA_C) $(CRONOLOGIA_H)
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all $(WARN) -I. \
	    -o $(@:.ok=) tests/host/cronologia_test.c $(CRONOLOGIA_C)
	$(@:.ok=)
	@touch $@

# --- el seguimiento (seguimiento/): lee desde fuera lo que cuentan las piezas de la lectura que ya estan en el juego. Solo lee
seguimiento: $(BUILD)/seguimiento/seguimiento.elf

$(BUILD)/seguimiento/seguimiento.elf: seguimiento/ps5.c seguimiento/seguimiento.c seguimiento/seguimiento.h lectura/bloque.h \
                                      sonda/comun_ps5.h tools/check_solo_lee.py $(BUILD)/host/seguimiento_test.ok
	@test -n "$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	@mkdir -p $(@D)
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -std=gnu11 -O2 -ffunction-sections -Wl,--gc-sections -o $@ seguimiento/ps5.c \
	    seguimiento/seguimiento.c
	$(PY) tools/check_solo_lee.py $@ seguimiento

$(BUILD)/host/seguimiento_test.ok: tests/host/seguimiento_test.c seguimiento/seguimiento.c seguimiento/seguimiento.h lectura/pieza.c \
                                   lectura/bloque.h
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all $(WARN) -DLEC_EN_EL_MAC \
	    -o $(@:.ok=) tests/host/seguimiento_test.c seguimiento/seguimiento.c lectura/pieza.c
	$(@:.ok=)
	@touch $@

# --- el presupuesto de memoria (presupuesto/): la pieza unica y las peticiones de memoria de FGNG, sacadas de su codigo sin
# cambiarlas, contra la memoria directa de la consola simulada
PRESUPUESTO_T := nucleo movimiento interfaz fsr3 efectos
$(BUILD)/host/presupuesto_test.ok: tests/host/presupuesto_test.c $(wildcard presupuesto/*.[ch]) compacto/lanza.c compacto/bloque.h integra/recorte.h \
                                   core/entry.c core/motion.c core/ui.c core/fsr3.c core/show.c core/core.h tools/trozos_memoria.py
	@mkdir -p $(@D) $(BUILD)/presupuesto
	$(PY) tools/trozos_memoria.py $(BUILD)/presupuesto
	for t in $(PRESUPUESTO_T); do $(HOSTCC) -std=gnu11 -O1 -g $(WARN) -Wno-unused-variable -Wno-unused-but-set-variable -I. \
	    -c -o $(BUILD)/presupuesto/$$t.o $(BUILD)/presupuesto/$$t.c || exit 1; done
	$(HOSTCC) -std=gnu11 -O1 -g $(WARN) -DCP_EN_EL_MAC -I. -o $(@:.ok=) tests/host/presupuesto_test.c presupuesto/directa.c \
	    compacto/lanza.c gpu/ng_gpu_words.c $(PRESUPUESTO_T:%=$(BUILD)/presupuesto/%.o)
	$(@:.ok=)
	@touch $@

# --- la prueba de entrada (entrada/): el nucleo de FGNG dentro del juego con su generacion en espera. No genera fotogramas. Junta la
# pieza unica, la del cambio de imagen y el nucleo, los tres como los compila FGNG
ENTRADA_C := entrada/entrada.c entrada/engancha.c entrada/nucleo.c entrada/comprueba.c
ENTRADA_H := entrada/entrada.h entrada/bloque.h compacto/bloque.h arranque/sistema.h sonda/posiciones.h common/ng_inject.h common/ng_launch.h
ENTRADA_GEN := $(BUILD)/entrada/gen/lanza_bin.c $(BUILD)/entrada/gen/stub_bin.c $(BUILD)/entrada/gen/core_img.c
entrada: $(BUILD)/entrada/entrada.elf

$(BUILD)/entrada/gen/lanza_bin.c: $(BUILD)/compacto/lanza.bin tools/bin2c.py
	@mkdir -p $(@D)
	$(PY) tools/bin2c.py ent_lanza_bin $< $@
$(BUILD)/entrada/gen/stub_bin.c: $(BUILD)/release/core/stub.bin tools/bin2c.py
	@mkdir -p $(@D)
	$(PY) tools/bin2c.py ng_stub_bin $< $@
$(BUILD)/entrada/gen/core_img.c: $(BUILD)/release/core/core.img tools/bin2c.py
	@mkdir -p $(@D)
	$(PY) tools/bin2c.py ng_core_img $< $@

$(BUILD)/entrada/entrada.elf: entrada/ps5.c $(ENTRADA_C) $(ENTRADA_H) $(ENTRADA_GEN) arranque/consola.h sonda/comun_ps5.h loader/access.h \
                              loader/hold.h $(BUILD)/host/entrada_test.ok
	@test -n "$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -std=gnu11 -O2 -ffunction-sections -Wl,--gc-sections -o $@ entrada/ps5.c $(ENTRADA_C) \
	    $(ENTRADA_GEN)

# el nucleo y la pieza del cambio de imagen compilados para este ordenador: tools/nucleo_nativo.py dice que cambia
ENTRADA_NAT := $(BUILD)/entrada/nativo
$(ENTRADA_NAT)/.ok: $(CORE_C) core/stub.c core/blobs.S core/blobs_fsr3.S $(wildcard core/*.h common/*.h gpu/*.h) tools/nucleo_nativo.py \
                    $(BUILD)/release/core/core.img
	$(PY) tools/nucleo_nativo.py $(@D)
	for f in $(patsubst core/%,$(ENTRADA_NAT)/%,$(filter core/%,$(CORE_C))) $(ENTRADA_NAT)/stub.c gpu/ng_gpu_words.c common/ng_switch.c; do \
	    $(HOSTCC) -std=gnu11 -O2 -g -fvisibility=hidden $(WARN) -Icore -c $$f -o $(@D)/$$(basename $$f .c).o || exit 1; done
	$(MAKE) -s --no-print-directory entrada-archivos
	@touch $@
.PHONY: entrada entrada-archivos
entrada-archivos: E := $(BUILD)/release/shaders
entrada-archivos:
	$(HOSTCC) -c $(ENTRADA_NAT)/blobs.S -o $(ENTRADA_NAT)/blobs.o $(call fsr3_blob_defs,release) \
	    $(foreach p,resolve snap clear prep keys write down up holes guard_ref guard_mask guard_grow guard_rec guard_apply ui_mask \
	        ui_check ui_hud0 ui_hud1 ui_motion0 ui_motion1 resolve_hdr,-DNG_MOTION_$(shell echo $(p) | tr a-z A-Z)='"$(E)/motion/$(p).ngs"') \
	    $(foreach p,view fill copy blend overlay overlay_hdr,-DNG_PROBE_$(shell echo $(p) | tr a-z A-Z)='"$(E)/probe/$(p).ngs"') \
	    -DNG_POST_SHARPEN='"$(E)/post/sharpen.ngs"' -DNG_POST_SHARPEN_HDR='"$(E)/post/sharpen_hdr.ngs"' \
	    -DNG_TEXT_TEXT='"$(E)/text/text.ngs"' -DNG_TEXT_TEXT_HDR='"$(E)/text/text_hdr.ngs"' \
	    -DNG_TEXT_FONT='"$(BUILD)/text_font.bin"' -DNG_TEXT_PICTURE='"$(BUILD)/text_sunset.bin"' -DNG_TEXT_CARD='"$(CARD_GLYPHS)"'

$(BUILD)/host/entrada_test.ok: tests/host/entrada_test.c tests/host/entrada_juego.h tests/host/entrada_gpu.h $(ENTRADA_C) $(ENTRADA_H) \
                               compacto/lanza.c $(ENTRADA_NAT)/.ok $(BUILD)/compacto/lanza.bin $(BUILD)/release/core/stub.bin
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=all $(WARN) -DCP_EN_EL_MAC -Icore \
	    -o $(@:.ok=) tests/host/entrada_test.c $(ENTRADA_C) compacto/lanza.c $(ENTRADA_NAT)/*.o
	$(@:.ok=) $(BUILD)/compacto/lanza.bin $(BUILD)/release/core/stub.bin $(BUILD)/release/core/core.img
	@touch $@

# --- 28 -> 56 en una pantalla con VRR: el reparto de FGNG (core/pace.c) con los tiempos medidos en la consola. 110: como es FGNG; 102:
# el mismo codigo con dos numeros cambiados, para una pantalla de 60: que reparta desde ahi, y que su comprobacion del orden de las
# imagenes no pida 2 ms de mas (a 56 por segundo no los hay, y no saltaba nunca)
$(BUILD)/host/ritmo_vrr_test.ok: tests/host/ritmo_vrr_test.c tests/host/pantalla_vrr.h tests/host/ritmo_traza.csv common/ng_pace.h $(ENTRADA_NAT)/.ok
	for u in 110 102; do d=$(BUILD)/ritmo/$$u; mkdir -p $$d/core $$d/common && m=$$([ $$u = 110 ] && echo 500 || echo 4000) && \
	    grep -q 'j->slot + g->tsc_hz / 500u)' $(ENTRADA_NAT)/pace.c && \
	    sed "s/j->slot + g->tsc_hz \/ 500u)/j->slot + g->tsc_hz \/ $${m}u)/" $(ENTRADA_NAT)/pace.c > $$d/core/pace.c && \
	    grep -q 'gap \* 10 >= slot \* 11' common/ng_pace.h && \
	    sed "s/gap \* 10 >= slot \* 11/gap * 100 >= slot * $$u/" common/ng_pace.h > $$d/common/ng_pace.h && \
	    $(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=all $(WARN) -DUMBRAL=$$u -Icore \
	        -o $$d/prueba tests/host/ritmo_vrr_test.c $$d/core/pace.c -lm && $$d/prueba tests/host/ritmo_traza.csv $$d/ritmo.csv || exit 1; done
	@touch $@

# --- las pasadas de FGNG en la GPU de un Mac (prototipo/mac/metal.sh): la misma imagen que en la CPU, y las versiones mas baratas
$(BUILD)/host/metal_test.ok: $(BUILD)/host/prototipo_test.ok prototipo/mac/metal.sh prototipo/mac/metal.mm prototipo/mac/variantes.hpp \
                             tools/mac/glsl2msl.py $(wildcard shaders/prototipo/*)
	prototipo/mac/metal.sh
	$(BUILD)/metal/metal $(BUILD)/metal fgng prueba
	@touch $@

# --- el tiempo de GPU libre (carga/): entra como la prueba de entrada, con una pieza que solo mide en lugar del nucleo de FGNG.
# No genera fotogramas
CARGA_C := carga/carga.c carga/juzga.c carga/salida.c entrada/engancha.c entrada/nucleo.c
CARGA_H := carga/carga.h carga/bloque.h entrada/entrada.c entrada/comprueba.c $(ENTRADA_H)
carga: $(BUILD)/carga/carga.elf
.PHONY: carga

$(BUILD)/carga/carga.ngs: carga/carga.comp tools/mac/un_shader.js $(wildcard shaders/common/*.glsl) $(BUILD)/release/gen/ng_switches.glsl
	@mkdir -p $(@D)
	node tools/mac/un_shader.js carga/carga.comp $(BUILD)/release/gen $@
$(BUILD)/carga/pieza.img: carga/pieza.c carga/shader.S carga/bloque.h $(BUILD)/carga/carga.ngs gpu/ng_gpu_words.c core/core.ld tools/check_blob.py \
                          $(wildcard core/*.h common/*.h gpu/*.h)
	$(BLOB_CC) $(BLOB_FLAGS) -fPIE -fvisibility=hidden -c carga/pieza.c -o $(@D)/pieza.o
	$(BLOB_CC) $(BLOB_FLAGS) -fPIE -fvisibility=hidden -c gpu/ng_gpu_words.c -o $(@D)/palabras.o
	$(BLOB_CC) $(BLOB_FLAGS) -fPIE -DCAR_SHADER='"$(BUILD)/carga/carga.ngs"' -c carga/shader.S -o $(@D)/shader.o
	ld.lld -pie --no-dynamic-linker -z norelro -z notext --apply-dynamic-relocs -e ng_core_entry -T core/core.ld \
	    -o $(@D)/pieza.elf $(@D)/pieza.o $(@D)/palabras.o $(@D)/shader.o
	llvm-objcopy -O binary $(@D)/pieza.elf $(@D)/pieza.whole
	$(PY) tools/check_blob.py cut $(@D)/pieza.whole $@
	$(PY) tools/check_blob.py core $(@D)/pieza.elf $@
$(BUILD)/carga/pieza_img.c: $(BUILD)/carga/pieza.img tools/bin2c.py
	$(PY) tools/bin2c.py car_pieza_img $< $@

$(BUILD)/carga/carga.elf: carga/ps5.c entrada/ps5.c $(CARGA_C) $(CARGA_H) $(ENTRADA_GEN) $(BUILD)/carga/pieza_img.c arranque/consola.h \
                          sonda/comun_ps5.h loader/access.h loader/hold.h $(BUILD)/host/carga_test.ok
	@test -n "$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -std=gnu11 -O2 -ffunction-sections -Wl,--gc-sections -o $@ carga/ps5.c $(CARGA_C) \
	    $(BUILD)/entrada/gen/lanza_bin.c $(BUILD)/entrada/gen/stub_bin.c $(BUILD)/carga/pieza_img.c

$(BUILD)/host/carga_test.ok: tests/host/carga_test.c tests/host/carga_gpu.h tests/host/entrada_juego.h $(CARGA_C) $(CARGA_H) carga/pieza.c \
                             compacto/lanza.c $(ENTRADA_NAT)/.ok $(BUILD)/compacto/lanza.bin $(BUILD)/release/core/stub.bin $(BUILD)/carga/pieza.img
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=all $(WARN) -DCP_EN_EL_MAC \
	    -DCAR_EN_EL_MAC -DCAR_SHADER='"$(BUILD)/carga/carga.ngs"' -Icore -o $(@:.ok=) tests/host/carga_test.c $(CARGA_C) carga/pieza.c \
	    compacto/lanza.c gpu/ng_gpu_words.c $(ENTRADA_NAT)/stub.o
	@for i in 0 1 2; do PARTE=$$i $(@:.ok=) $(BUILD)/compacto/lanza.bin $(BUILD)/release/core/stub.bin $(BUILD)/carga/pieza.img & p="$$p $$!"; done; \
	    for i in $$p; do wait $$i || mal=1; done; test -z "$$mal"
	@touch $@

# --- la integracion (integra/): el nucleo de FGNG con las mejoras medidas en el prototipo de 28 a 56 (tools/nucleo_integrado.py dice cuales
# y las pone en una copia), y el cargador que lo mete en el juego. core/ no cambia: las pruebas anteriores salen iguales, byte a byte
INT := $(BUILD)/integra
INT_F := $(INT)/fuente
INT_NGS := $(VRR)/shaders/snap_medio.ngs $(VRR)/shaders/resolve_atajo.ngs $(INT)/resolve_atajo10.ngs $(INT)/ui_hud0.ngs $(INT)/ui_hud1.ngs
INT_CORE := $(patsubst %,$(INT_F)/%,$(CORE_C))
INT_BLOBS = $(call fsr3_blob_defs,release) \
    $(foreach p,clear prep keys write down up holes guard_ref guard_mask guard_grow guard_rec guard_apply ui_mask ui_check \
        ui_motion0 ui_motion1,-DNG_MOTION_$(shell echo $(p) | tr a-z A-Z)='"$(BUILD)/release/shaders/motion/$(p).ngs"') \
    -DNG_MOTION_UI_HUD0='"$(INT)/ui_hud0.ngs"' -DNG_MOTION_UI_HUD1='"$(INT)/ui_hud1.ngs"' \
    -DNG_MOTION_SNAP='"$(VRR)/shaders/snap_medio.ngs"' -DNG_MOTION_RESOLVE='"$(VRR)/shaders/resolve_atajo.ngs"' \
    -DNG_MOTION_RESOLVE_HDR='"$(INT)/resolve_atajo10.ngs"' \
    $(foreach p,view fill copy blend overlay overlay_hdr,-DNG_PROBE_$(shell echo $(p) | tr a-z A-Z)='"$(BUILD)/release/shaders/probe/$(p).ngs"') \
    $(foreach p,sharpen sharpen_hdr,-DNG_POST_$(shell echo $(p) | tr a-z A-Z)='"$(BUILD)/release/shaders/post/$(p).ngs"') \
    $(foreach p,text text_hdr,-DNG_TEXT_$(shell echo $(p) | tr a-z A-Z)='"$(BUILD)/release/shaders/text/$(p).ngs"') \
    -DNG_TEXT_FONT='"$(BUILD)/text_font.bin"' -DNG_TEXT_PICTURE='"$(BUILD)/text_sunset.bin"' -DNG_TEXT_CARD='"$(CARD_GLYPHS)"'

$(INT_F)/.ok: tools/nucleo_integrado.py $(CORE_C) $(wildcard core/* common/* gpu/* switches/* shaders/motion/* shaders/integra/*) \
              shaders/prototipo/atajo.glsl integra/latencia.h
	$(PY) tools/nucleo_integrado.py $(@D)
	@touch $@
$(INT)/resolve_atajo10.ngs: $(INT_F)/.ok tools/mac/un_shader.js $(wildcard shaders/common/*.glsl) $(BUILD)/release/gen/ng_switches.glsl
	node tools/mac/un_shader.js $(INT_F)/shaders/resolve_atajo.comp $(BUILD)/release/gen $@ -DATAJO=16.0 -DNG_HDR=1
# que elementos de la interfaz del juego hay a la vista, sin fiarse de los bordes quietos de una camara parada
$(INT)/ui_hud0.ngs $(INT)/ui_hud1.ngs: $(INT)/ui_hud%.ngs: $(INT_F)/.ok tools/mac/un_shader.js $(wildcard shaders/common/*.glsl) $(BUILD)/release/gen/ng_switches.glsl
	node tools/mac/un_shader.js $(INT_F)/shaders/uihud.comp $(BUILD)/release/gen $@ -DHALF=$*
$(INT)/core/core.img: $(INT_F)/.ok $(INT_NGS) $(BUILD)/release/core/core.img
	@mkdir -p $(@D)
	for f in $(INT_CORE); do $(BLOB_CC) $(BLOB_FLAGS) -DNG_TIEMPOS_GPU -fPIE -fvisibility=hidden -c $$f -o $(@D)/$$(basename $$f .c).o || exit 1; done
	$(BLOB_CC) $(BLOB_FLAGS) -fPIE $(INT_BLOBS) -c $(INT_F)/core/blobs.S -o $(@D)/blobs.o
	ld.lld -pie --no-dynamic-linker -z norelro -z notext --apply-dynamic-relocs -e ng_core_entry -T core/core.ld \
	    -o $(@D)/core.elf $(patsubst %.c,$(@D)/%.o,$(notdir $(CORE_C))) $(@D)/blobs.o
	llvm-objcopy -O binary $(@D)/core.elf $(@D)/core.whole
	$(PY) tools/check_blob.py cut $(@D)/core.whole $@
	$(PY) tools/check_blob.py core $(@D)/core.elf $@

# el mismo nucleo para este ordenador, y con el las piezas que se le enganchan al juego: el cambio de imagen y el escalador
INT_NAT := $(INT)/nativo
$(INT_NAT)/.ok: $(INT)/core/core.img tools/nucleo_nativo.py
	@mkdir -p $(@D)
	d=$$(pwd) && cd $(INT_F) && $(PY) $$d/tools/nucleo_nativo.py $$d/$(@D) integra
	for f in $(patsubst core/%,$(INT_NAT)/%,$(filter core/%,$(CORE_C))) $(INT_NAT)/stub.c $(INT_NAT)/applystub.c $(INT_F)/gpu/ng_gpu_words.c $(INT_F)/common/ng_switch.c; do \
	    $(HOSTCC) -std=gnu11 -O2 -g -fvisibility=hidden $(WARN) -DNG_TIEMPOS_GPU -I$(INT_F)/core -c $$f -o $(@D)/$$(basename $$f .c).o || exit 1; done
	$(HOSTCC) -c $(INT_NAT)/blobs.S -o $(INT_NAT)/blobs.o $(INT_BLOBS)
	@touch $@

# el cargador. Dos programas del mismo codigo: integra-espera.elf conecta todo y no genera; integra-GENERA.elf genera 15 segundos
# cuando quien juega avisa y, si dice que siga, cinco minutos
INT_C := integra/integra.c integra/conecta.c integra/medida.c integra/juicio.c integra/salida.c entrada/engancha.c entrada/nucleo.c
INT_H := $(wildcard integra/*.h) $(ENTRADA_H) entrada/entrada.c entrada/comprueba.c common/ng_apply.h common/ng_pace.h common/ng_switch.h switches/switches.def
INT_CC := -include integra/recorte.h # lo que se le quita al juego, menos que en los programas anteriores
INT_GEN := $(BUILD)/entrada/gen/lanza_bin.c $(BUILD)/entrada/gen/stub_bin.c $(INT)/gen/escala_bin.c $(INT)/gen/nucleo_img.c
integra: $(INT)/integra-espera.elf $(INT)/integra-GENERA.elf
.PHONY: integra
$(INT)/gen/escala_bin.c: $(BUILD)/release/core/applystub.bin tools/bin2c.py
	@mkdir -p $(@D)
	$(PY) tools/bin2c.py int_escala_bin $< $@
$(INT)/gen/nucleo_img.c: $(INT)/core/core.img tools/bin2c.py
	@mkdir -p $(@D)
	$(PY) tools/bin2c.py int_nucleo_img $< $@
$(INT)/integra-espera.elf: INT_GENERA := 0 -DINT_SIN_GENERAR
$(INT)/integra-GENERA.elf: INT_GENERA := 1
$(INT)/integra-espera.elf $(INT)/integra-GENERA.elf: integra/ps5.c entrada/ps5.c $(INT_C) $(INT_H) $(INT_GEN) arranque/consola.h \
        sonda/comun_ps5.h loader/access.h loader/hold.h $(BUILD)/host/integra_test.ok
	@test -n "$(PS5_PAYLOAD_SDK)" || { echo "set PS5_PAYLOAD_SDK (ps5-payload-dev SDK)"; exit 1; }
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang $(WARN) -std=gnu11 -O2 -ffunction-sections -Wl,--gc-sections $(INT_CC) -DINT_GENERA=$(INT_GENERA) -o $@ integra/ps5.c \
	    $(INT_C) common/ng_switch.c $(INT_GEN)
	@# el de espera no lleva el codigo que quita la espera; el otro si
	@if LC_ALL=C grep -aq "espera quitada en el segundo" $@; then test "$@" = "$(INT)/integra-GENERA.elf"; else test "$@" = "$(INT)/integra-espera.elf"; fi \
	    || { echo "$@: el codigo que genera no esta donde toca"; rm -f $@; exit 1; }

$(BUILD)/host/integra_test.ok: tests/host/integra_test.c tests/host/integra_gpu.h tests/host/entrada_gpu.h tests/host/entrada_juego.h tests/host/pantalla_vrr.h \
                               $(INT_C) $(INT_H) compacto/lanza.c $(INT_NAT)/.ok $(BUILD)/compacto/lanza.bin $(BUILD)/release/core/stub.bin \
                               $(BUILD)/release/core/applystub.bin
	@mkdir -p $(@D)
	$(HOSTCC) -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=all $(WARN) $(INT_CC) -DCP_EN_EL_MAC -Icore \
	    -o $(@:.ok=) tests/host/integra_test.c $(INT_C) compacto/lanza.c $(INT_NAT)/*.o
	@for i in 0 1 2; do PARTE=$$i $(@:.ok=) $(BUILD)/compacto/lanza.bin $(BUILD)/release/core/stub.bin $(INT)/core/core.img \
	    $(BUILD)/release/core/applystub.bin & p="$$p $$!"; done; for i in $$p; do wait $$i || mal=1; done; test -z "$$mal"
	@touch $@
