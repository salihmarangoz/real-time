# From the project folder: make -f tools/acoustics/Makefile. Links the engine's Vulkan layer and the hall's geometry.
# SRC=other/src B=build/acoustics/other builds against another version of the engine.
SRC  := src
CXXFLAGS = -std=c++20 -O2 -march=x86-64-v3 -Wall -Wno-unused-result -Wno-misleading-indentation -Wno-missing-field-initializers -Wno-unused-function -Wno-parentheses -Wno-sign-compare -I$(SRC)
B    := build/acoustics
OBJ  := $(B)/acoustics.o $(B)/wave.o $(B)/gpu.o $(B)/geometry.o
GLSL := $(wildcard tools/acoustics/*.comp)
all: $(B)/acoustics $(GLSL:tools/acoustics/%=build/acoustics/spv/%.spv)
$(B)/acoustics: $(OBJ)
	g++ -o $@ $^ -lvulkan -lpthread
$(B)/%.o: tools/acoustics/%.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -MMD -MP -c -o $@ $<
$(B)/gpu.o: $(SRC)/core/gpu.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -MMD -MP -c -o $@ $<
$(B)/geometry.o: $(SRC)/cistern/geometry.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -MMD -MP -c -o $@ $<
# not in build/spv, because the demo compiles everything in there when it starts; the engine finds them from there, so the folder must exist
build/acoustics/spv/%.spv: tools/acoustics/%
	@mkdir -p $(@D) build/spv
	glslang -V --quiet --target-env vulkan1.4 -P'#extension GL_GOOGLE_include_directive : require' -Ishaders/common -Itools/acoustics --depfile $@.d -o $@ $< || (rm -f $@; exit 1)
-include $(OBJ:.o=.d) $(wildcard build/acoustics/spv/*.d)
