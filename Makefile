# Ubuntu 26.04: sudo apt install g++ make glslang-tools libvulkan-dev libsdl3-dev. Then make, and build/rt finds assets/ and music/out/ in this folder.
CXXFLAGS = -std=c++20 -O2 -march=x86-64-v3 -Wall -Wno-unused-result -Wno-misleading-indentation -Wno-missing-field-initializers -Wno-unused-function -Wno-parentheses -Wno-sign-compare
SRC  := $(sort $(shell find src third_party -name '*.cpp'))      # sorted, so that everybody gets the same program, byte for byte
OBJ  := $(SRC:%.cpp=build/obj/%.o)
GLSL := $(shell find shaders -name '*.comp' -o -name '*.vert' -o -name '*.frag')
SPV  := $(GLSL:shaders/%=build/spv/%.spv)
all: build/rt $(SPV) out
out:
	@mkdir out
build/rt: $(OBJ)
	g++ -o $@ $^ -lvulkan -lSDL3 -lpthread
build/obj/%.o: %.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -MMD -MP -c -o $@ $<
build/spv/%.spv: shaders/%
	@mkdir -p $(@D)
	@glslang -V --quiet --target-env vulkan1.4 -P'#extension GL_GOOGLE_include_directive : require' -Ishaders/common -Ishaders --depfile $@.d -o $@ $< || (rm -f $@; exit 1)
clean:
	rm -rf build
-include $(OBJ:.o=.d) $(SPV:=.d)

# The same program for Windows 10 and 11, x64: make windows. Needs g++-mingw-w64-x86-64-posix and curl.
MINGW = x86_64-w64-mingw32-
SDL   = 3.4.22
SDLIS = ae41d22d9ce52214e9d691415caaa1205d9e3eedd0a903a87b0202dba73975c0
SDLAT = build-win/SDL3-$(SDL)/x86_64-w64-mingw32
WOBJ := $(SRC:%.cpp=build-win/obj/%.o)
windows: build-win/real-time.exe build-win/SDL3.dll $(SPV)
# -muse-unaligned-vector-move: Windows keeps the stack aligned to 16 bytes only, and g++ would spill AVX's 32 there as if it were more
WFLAGS = $(CXXFLAGS) -D_FILE_OFFSET_BITS=64 -Wa,-muse-unaligned-vector-move -Ibuild-win/include -I$(SDLAT)/include
build-win/obj/src/core/os_windows.o: WFLAGS += -march=x86-64
build-win/real-time.exe: $(WOBJ) build-win/obj/about.o build-win/libdll.a
	$(MINGW)g++-posix -static -s -mwindows -Wl,--stack,8388608 -o $@ $^
# SDL3.dll and vulkan-1.dll are looked for when the first of their functions is called, so that the program itself can say that one is missing. The lists are what the objects lack
build-win/libdll.a: $(WOBJ)
	for d in SDL3:SDL_ vulkan-1:vk; do { echo "LIBRARY $${d%:*}.dll"; echo EXPORTS; $(MINGW)nm -u $^ | grep -oE "\b$${d#*:}[A-Za-z]\w*" | sort -u; } > build-win/$${d%:*}.def; $(MINGW)dlltool -d build-win/$${d%:*}.def -y build-win/lib$${d%:*}.a; done
	printf 'create $@\naddlib build-win/libSDL3.a\naddlib build-win/libvulkan-1.a\nsave\nend\n' | $(MINGW)ar -M
build-win/obj/%.o: %.cpp $(SDLAT)/include
	@mkdir -p $(@D)
	$(MINGW)g++-posix $(WFLAGS) -MMD -MP -c -o $@ $<
build-win/obj/about.o: $(wildcard src/windows/*)
	@mkdir -p $(@D)
	$(MINGW)windres -I src/windows src/windows/real-time.rc $@
$(SDLAT)/include:
	mkdir -p build-win/include && ln -sfn /usr/include/vulkan /usr/include/vk_video build-win/include/
	curl -sLo build-win/sdl.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$(SDL)/SDL3-devel-$(SDL)-mingw.tar.gz
	echo "$(SDLIS)  build-win/sdl.tar.gz" | sha256sum -c --quiet && tar xzf build-win/sdl.tar.gz -C build-win
build-win/SDL3.dll: $(SDLAT)/include
	cp $(SDLAT)/bin/SDL3.dll $@
-include $(WOBJ:.o=.d)
