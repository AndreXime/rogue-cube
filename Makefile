CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers
LDLIBS   := -lvulkan -lX11 -lpthread
GLSLANG  := tools/bin/glslang
GLSLANG_URL := https://github.com/KhronosGroup/glslang/releases/download/main-tot/glslang-main-linux-x86_64-release.tar.gz

SHADERS := shaders/block.vert.spv shaders/block.frag.spv

all: mine $(SHADERS)

mine: src/main.cpp $(wildcard src/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDLIBS)

shaders/%.spv: shaders/% $(GLSLANG)
	$(GLSLANG) -V $< -o $@

$(GLSLANG):
	mkdir -p tools
	curl -sL $(GLSLANG_URL) | tar xz -C tools bin/glslang

run: all
	./mine

logic_test: tests/logic_test.cpp $(wildcard src/*.hpp)
	$(CXX) $(CXXFLAGS) -Isrc $< -o $@

test: logic_test
	./logic_test

clean:
	rm -f mine logic_test shaders/*.spv

.PHONY: all run test clean
