TOOLCHAIN ?= $(HOME)/opt/arm-gnu-toolchain-14.3.rel1-aarch64-arm-none-eabi
export PATH := $(TOOLCHAIN)/bin:$(PATH)
FLAGS = -std=c++14 -fno-exceptions -fno-rtti -Wall -Wextra -Isrc/core
.PHONY: firmware test sanitize bench evidence
firmware:
	$(MAKE) -C vendor/libDaisy
	$(MAKE) -C firmware LIBDAISY_DIR=$(CURDIR)/vendor/libDaisy
build/native: tests/native.cpp $(wildcard src/core/*.h)
	mkdir -p build
	$(CXX) $(FLAGS) -O2 $< -o $@
test: build/native
	./build/native
sanitize:
	mkdir -p build
	$(CXX) $(FLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover=all tests/native.cpp -o build/sanitized
	LD_PRELOAD="$(shell $(CXX) -print-file-name=libasan.so)$${LD_PRELOAD:+:$$LD_PRELOAD}" ./build/sanitized
bench: build/native
	./build/native bench
evidence: build/native
	./build/native evidence
	python3 tests/plots.py
