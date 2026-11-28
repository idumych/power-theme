# Power Theme for VitruvianOS (V\OS), a BeOS-like OS based on Linux.
# Makefile includes this on V\OS, where vos-dev's headers are installed:
#
#   make
#   make install [DESTDIR=...]
#
# V\OS runs Haiku's app_server, so the window decorators and control looks
# are built as on Haiku, by build-decorators.sh, against the app_server of
# the V\OS build they run on.

BUILD := build/vos
APP := $(BUILD)/PowerTheme
SHELF := $(BUILD)/PowerShelf
SOURCE := $(BUILD)/data/PowerTheme

VOS_HEADERS ?= /system/develop/headers
PRIVATE := $(VOS_HEADERS)/private
override CXXFLAGS += -O2 -Wall -Wno-multichar -fPIC -std=gnu++17 -DAPP_VOS \
	$(shell pkg-config --cflags vos) -I$(VOS_HEADERS)/os/be_apps/Tracker \
	-I$(PRIVATE) -I$(PRIVATE)/interface -I$(PRIVATE)/shared -I$(PRIVATE)/app
LIBS := $(shell pkg-config --libs vos) -ltranslation

SOURCES := $(wildcard src/themes/*.cpp)
OBJECTS := $(patsubst src/themes/%.cpp,$(BUILD)/themes/%.o,$(SOURCES))
SHELF_OBJECTS := $(BUILD)/shelf/PowerShelf.o $(BUILD)/shelf/Leopard.o \
	$(BUILD)/shelf/Canvas.o $(BUILD)/themes/IconTheme.o \
	$(BUILD)/themes/DataDirectories.o

all: $(APP) $(SHELF) decorator-source

$(BUILD)/themes/%.o: src/themes/%.cpp $(wildcard src/themes/*.h)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/shelf/%.o: src/shelf/%.cpp $(wildcard src/shelf/*.h) \
		src/themes/IconTheme.h
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -Isrc/themes -c $< -o $@

# Strip while linking: xres appends the resources, which a later strip drops.
# rc appends .rsrc to a name without it.
$(APP): $(OBJECTS) src/themes/Themes.rdef
	$(CXX) $(LDFLAGS) -s -o $@ $(OBJECTS) $(LIBS)
	rc -o $(BUILD)/Themes.rsrc src/themes/Themes.rdef
	xres -o $(abspath $@) $(abspath $(BUILD)/Themes.rsrc)

$(SHELF): $(SHELF_OBJECTS) src/shelf/PowerShelf.rdef
	$(CXX) $(LDFLAGS) -s -o $@ $(SHELF_OBJECTS) $(LIBS) -ltracker
	rc -o $(BUILD)/PowerShelf.rsrc src/shelf/PowerShelf.rdef
	xres -o $(abspath $@) $(abspath $(BUILD)/PowerShelf.rsrc)

# The add-ons' sources, as build-decorators.sh finds them next to it
decorator-source:
	rm -rf $(SOURCE)
	mkdir -p $(SOURCE)/source/src
	cp src/themes/build-decorators.sh src/themes/AddOnGuard.cpp $(SOURCE)/
	cp -R src/decorator src/controllook src/controllook-kit src/smoke \
		src/dano src/tidy src/leopard src/gershwix src/next src/system7 \
		src/qnx src/third_party $(SOURCE)/source/src/
	mkdir -p $(SOURCE)/source/build-headers
	cp -R build-headers/freetype2 $(SOURCE)/source/build-headers/
	cp LICENSE $(SOURCE)/source/

clean:
	rm -rf $(BUILD)

.PHONY: all decorator-source clean
