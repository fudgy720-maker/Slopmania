TITLE      := osu!mania PS4
VERSION    := 01.00
TITLE_ID   := OSUM00001
CONTENT_ID := IV0000-OSUM00001_00-OSUMANIAPS400000
UPDATE_CONTENT_ID := IV0000-OSUM00001_00-OSUMANIAUPD00001
UPDATE_PKG := OSUM00001-UPDATE-01.01.pkg
PAID       := 0x3800000000000011

ifeq ($(OO_PS4_TOOLCHAIN),)
$(error Set OO_PS4_TOOLCHAIN to the PacBrew OpenOrbis SDK directory)
endif

SDK      := $(OO_PS4_TOOLCHAIN)
BIN      := $(SDK)/bin
CC       := $(BIN)/orbis-clang
CXX      := $(BIN)/orbis-clang++
PKGCONF  := $(BIN)/orbis-pkg-config
MKSFO    := $(BIN)/orbis-mksfo
MKGP4    := $(BIN)/orbis-mkgp4
MKPKG    := $(BIN)/orbis-mkpkg
ELF2SELF := $(BIN)/orbis-elf2self

SDL_CFLAGS := $(shell $(PKGCONF) --cflags sdl2 SDL2_image SDL2_mixer SDL2_ttf)
SDL_LIBS   := $(filter-out -lSDL2main,$(shell $(PKGCONF) --static --libs SDL2_mixer SDL2_ttf SDL2_image sdl2))
COMMON     := -O2 -mno-red-zone -ffunction-sections -fdata-sections \
              -DSDL_MAIN_HANDLED -Iinclude -Isrc $(SDL_CFLAGS)
CFLAGS     := $(COMMON) -std=c11
CXXFLAGS   := $(COMMON) -std=c++17
LDFLAGS    := -Wl,--gc-sections

CPP_SOURCES := $(wildcard src/*.cpp)
C_SOURCES   := $(wildcard src/*.c)
HEADERS     := $(wildcard include/*.h src/*.h src/*.hpp)
OBJECTS     := $(patsubst src/%.cpp,build/%.o,$(CPP_SOURCES)) \
               $(patsubst src/%.c,build/%.o,$(C_SOURCES))

all: $(CONTENT_ID).pkg

deps:
	mkdir -p build sce_sys sce_module assets/default_songs
	@if [ ! -f sce_sys/icon0.png ]; then python3 scripts/create_icon.py sce_sys/icon0.png; fi

sce_sys/icon0.png:
	mkdir -p sce_sys
	python3 scripts/create_icon.py $@

build/%.o: src/%.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/%.o: src/%.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/game.elf: $(OBJECTS)
	$(CXX) $(LDFLAGS) -Wl,-Map,build/game.map -o $@ $^ $(SDL_LIBS) -lm

eboot.bin: build/game.elf
	$(ELF2SELF) --paid $(PAID) --elf build/game.oelf $< $@

sce_sys/param.sfo: Makefile
	$(BIN)/orbis-mksfo \
	    -i APP_TYPE=1 -i ATTRIBUTE=0 -i SYSTEM_VER=1020 -i DOWNLOAD_DATA_SIZE=0 \
	    -s 8 APP_VER=$(VERSION) -s 8 VERSION=$(VERSION) \
	    -s 4 CATEGORY=gd -s 4 FORMAT=obs \
	    -s 48 CONTENT_ID=$(CONTENT_ID) -s 12 TITLE_ID=$(TITLE_ID) \
	    -s 128 'TITLE=$(TITLE)' $@

$(CONTENT_ID).pkg: FORCE eboot.bin sce_sys/param.sfo sce_sys/icon0.png sce_module/README.txt scripts/package.py
	python3 scripts/package.py \
	    --sdk "$(SDK)" --content-id "$(CONTENT_ID)" --output "$@" \
	    --update-content-id "$(UPDATE_CONTENT_ID)" --update-output "$(UPDATE_PKG)"

clean:
	rm -rf build eboot.bin pkg.gp4 pkg-update.gp4 sce_sys/param.sfo $(CONTENT_ID).pkg $(UPDATE_PKG)

FORCE:

.PHONY: all deps clean FORCE
