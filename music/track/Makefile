# From the project folder: make -s -k -C music/track   (render.sh does it). A section that doesn't compile keeps its last good object, so the others can still be heard.
ROOT = ../..
B = $(ROOT)/build/track
OBJ = $(patsubst %.cpp,$(B)/%.o,$(filter-out lab.cpp,$(wildcard *.cpp)))
FLAGS = -std=c++20 -O3 -march=native -ffast-math -Wall -Wno-unused-result -Wno-misleading-indentation -Wno-parentheses -Wno-missing-braces
all: $(OBJ)
$(B)/%.o: %.cpp $(wildcard *.h)
	@mkdir -p $(B)
	g++ $(FLAGS) -c -o $@.new $< && mv $@.new $@
link:
	g++ -o $(B)/track.new $(wildcard $(OBJ)) -lpthread && mv $(B)/track.new $(B)/track
lab: $(B)/lab.o
	g++ -o $(B)/lab $(B)/lab.o $(B)/kit.o $(B)/mix.o -lpthread
