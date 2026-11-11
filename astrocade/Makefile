# ISS Tracker for the Bally Astrocade. Standalone zmac, in the mold of the
# other Astrocade FujiNet clients (netcat, news, the card games): the build
# is build.sh (zmac + the layout checks), this file is the convenience
# wrapper.

SRCS := iss.asm HVGLIB.H $(wildcard *.inc)
MAME_DIR ?= $(HOME)/Workspace/mame
MAME := SDL_AUDIODRIVER=dummy $(MAME_DIR)/mame astrocde -rompath $(MAME_DIR)/roms

all: build/iss.bin

build/iss.bin: $(SRCS) build.sh tools/checkrom.py tools/checksize.py
	./build.sh

run: build/iss.bin
	./run.sh

# Headless screenshots of the DEMO=1 build (canned data; no FujiNet, the
# cart device points at a dead port): map, crew screen, map again.
shot:
	DEMO=1 ./build.sh
	rm -f build/shot/astrocde/*.png
	FUJINET_TCP=127.0.0.1:1 $(MAME) \
	    -cartslot fujinet -cart $(CURDIR)/build/iss.bin \
	    -autoboot_script emu/shot.lua -video none -sound none \
	    -seconds_to_run 20 -snapshot_directory $(CURDIR)/build/shot
	@ls build/shot/astrocde/
	./build.sh            # leave the real client in build/iss.bin

# The raster check: the shot's two map frames, scanline by scanline,
# against the generator's preview (tools/cmpmap.py).
check: shot
	python3 tools/cmpmap.py build/shot/astrocde/0000.png \
	    build/shot/astrocde/0002.png

# Headless live run against fujinet-pc (FUJINET_TCP, default
# 127.0.0.1:9995): position, crew screen, ground track.
smoke: build/iss.bin
	rm -f build/smoke/astrocde/*.png
	FUJINET_DEBUG=$${FUJINET_DEBUG:-1} $(MAME) \
	    -cartslot fujinet -cart $(CURDIR)/build/iss.bin \
	    -autoboot_script emu/smoke.lua -video none -sound none \
	    -seconds_to_run 90 -snapshot_directory $(CURDIR)/build/smoke
	@ls build/smoke/astrocde/

# Regenerate map.inc/bands.inc + workfiles/preview.png from the Blue
# Marble image (downloaded once into tools/cache/; needs Pillow + numpy).
regen-map:
	python3 tools/mkmap.py

# Regenerate demo.inc from the live feeds.
demo-data:
	python3 tools/mkdemo.py

clean:
	rm -f build/iss.bin build/iss.lst build/flags.inc

.PHONY: all run shot check smoke regen-map demo-data clean
