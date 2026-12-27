# ORRERY -- by Synth Centric -- for Playdate
#
#   make            build ORRERY.pdx (device pdex.elf + Simulator pdex.so);
#                   needs the Playdate SDK (PLAYDATE_SDK_PATH or ~/.Playdate/config)
#   make test       host tests (no SDK): engine, harmony, generators, saves,
#                   and CORROSION's own 44 checks
#   make album      the eight album scenes as audio in build/album (host)
#   make tour       every screen as a PNG in build/screens (host)
#   make audio      a 3-minute performance as a WAV in build/ (host)
#   make soak       60 minutes of music with everything on (host)
#   make launcher   regenerate Source/launcher/*.png from the game's renderer
#   make video      a captioned screen recording of the host simulator (ffmpeg)
#
# corrosion/ is CORROSION from ETCH, copied unmodified; make check refuses to
# build if it has changed (cd corrosion && sha256sum -c SHA256SUMS).

HEAP_SIZE  = 8388208
STACK_SIZE = 61800
PRODUCT    = ORRERY.pdx

SDK = ${PLAYDATE_SDK_PATH}
ifeq ($(SDK),)
	SDK = $(shell egrep '^\s*SDKRoot' ~/.Playdate/config 2>/dev/null | head -n 1 | cut -c9-)
endif

HOSTCC ?= cc
HOSTFLAGS = -std=c99 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -Icorrosion

CORE_SRC = src/harmony.c src/dsp.c src/drums.c src/music.c src/scenes.c src/save.c
UI_SRC   = src/gfx.c src/font.c src/ui.c
CORR_SRC = corrosion/corrosion.c corrosion/pattern.c corrosion/names.c

SRC     = platform/main.c platform/syscalls.c $(CORE_SRC) $(UI_SRC) $(CORR_SRC)
UINCDIR = src corrosion platform
VPATH  += src:corrosion:platform

.PHONY: check test tour audio soak launcher host video album
all: check

ifneq ($(SDK),)
include $(SDK)/C_API/buildsupport/common.mk
else
all:
	@echo "Playdate SDK not found: set PLAYDATE_SDK_PATH (make test works without it)"
endif

check:
	@echo "  CHECK   corrosion/SHA256SUMS (CORROSION from ETCH, unmodified)"
	@cd corrosion && sha256sum --quiet -c SHA256SUMS

build/test_core: tests/test_core.c $(CORE_SRC) $(UI_SRC) $(CORR_SRC) src/*.h
	@mkdir -p build
	$(HOSTCC) $(HOSTFLAGS) -o $@ tests/test_core.c $(CORE_SRC) $(UI_SRC) $(CORR_SRC) -lm

build/test_corrosion: corrosion/tests/test_generator.c $(CORR_SRC)
	@mkdir -p build
	$(HOSTCC) -std=c99 -O2 -Icorrosion -o $@ corrosion/tests/test_generator.c $(CORR_SRC)

build/sim: host/sim.c $(CORE_SRC) $(UI_SRC) $(CORR_SRC) src/*.h
	@mkdir -p build
	$(HOSTCC) $(HOSTFLAGS) -o $@ host/sim.c $(CORE_SRC) $(UI_SRC) $(CORR_SRC) -lm

host: build/sim

test: check build/test_core build/test_corrosion
	./build/test_corrosion | tail -1
	./build/test_core

tour: build/sim
	@rm -rf build/screens build/simdata && mkdir -p build/screens build/simdata
	ORRERY_DATA=build/simdata ./build/sim tour build/screens
	python3 tools/pbm2png.py build/screens --scale 2

album: build/sim
	mkdir -p build/album
	ORRERY_DATA=build/simdata ./build/sim album build/album
audio: build/sim
	@rm -rf build/simdata && mkdir -p build/simdata
	ORRERY_DATA=build/simdata ./build/sim audio build 180

soak: build/sim
	@rm -rf build/simdata && mkdir -p build/simdata
	ORRERY_DATA=build/simdata ./build/sim soak 60

launcher: build/sim
	./build/sim launcher Source/launcher
	python3 tools/pbm2png.py Source/launcher --launcher

# a captioned screen recording of the host simulator (needs ffmpeg)
video: build/sim
	@rm -rf build/simdata build/vid && mkdir -p build/simdata build/vid
	ORRERY_DATA=build/simdata ./build/sim video build/vid
	ffmpeg -loglevel error -y -f rawvideo -pix_fmt gray -s 400x262 -r 30 -i build/vid/video.gray -i build/vid/video.wav \
	 -vf "format=rgb24,lutrgb=r='if(gt(val,200),177,if(gt(val,64),233,49))':g='if(gt(val,200),175,if(gt(val,64),230,47))':b='if(gt(val,200),168,if(gt(val,64),221,40))',scale=800:524:flags=neighbor" \
	 -c:v libx264 -crf 18 -pix_fmt yuv420p -c:a aac -b:a 160k -shortest build/orrery_sim.mp4
