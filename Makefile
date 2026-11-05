all : flash

TARGET:=src/main
TARGET_EXT:=cpp

BUILD_DIR := build

TARGET_MCU?=CH32V003
ADDITIONAL_C_FILES += src/interrupts.cpp

ALL_CPP_SRCS := src/main.cpp $(ADDITIONAL_C_FILES)
ASM_FILES    := $(ALL_CPP_SRCS:.cpp=.s)

include ../ch32fun/ch32fun/ch32fun.mk
V := $(shell riscv64-unknown-elf-gcc -dumpversion)

CFLAGS += -Wall -Wextra -Wno-unused-parameter -DCPLUSPLUS -fno-exceptions -fno-rtti -std=c++20 -O1 -fconcepts-diagnostics-depth=3
CFLAGS += -isystem /usr/include/newlib/c++/$(V)/riscv64-unknown-elf/rv32e/ilp32e \
          -isystem /usr/include/newlib/c++/$(V)/riscv64-unknown-elf \
          -isystem /usr/include/newlib/c++/$(V)


HEADERS := $(shell find src -name "*.hpp")

CHECK_DIR := build/check_headers

$(CHECK_DIR):
	@mkdir -p $(CHECK_DIR)
flash : cv_flash
clean : cv_clean

view_macros:
	@mkdir -p $(BUILD_DIR)
	$(PREFIX)-gcc -E -x c++ src/pin.hpp $(CFLAGS) \
		-o $(PREPROCESSED_PIN)

%.s: %.cpp
	riscv64-unknown-elf-gcc $(CFLAGS) -S $< -march=rv32ec -mabi=ilp32e $(EXTRA_ASM_FLAGS) -fverbose-asm -g0 -o $*.raw.s
	riscv64-unknown-elf-c++filt < $*.raw.s > $@
	@rm -f $*.raw.s

view_assembly: CFLAGS := $(filter-out -flto,$(CFLAGS))
view_assembly: EXTRA_ASM_FLAGS := -DINSPECTION_BUILD
view_assembly: $(ASM_FILES)

view_assembly_release: CFLAGS := $(filter-out -flto,$(CFLAGS))
view_assembly_release: $(ASM_FILES)


SHELL := /bin/bash

check-headers:
	@set -euo pipefail; \
	tmpdir=$$(mktemp -d); \
	trap 'rm -rf "$$tmpdir"' EXIT; \
	export CHECK_HEADERS_TMPDIR="$$tmpdir"; \
	find . -type f \( -name '*.hpp' -o -name '*.h' \) \
	   -not -path './build/*' \
	   -not -path './.git/*' \
	   -print0 \
	| xargs -0 -P "$$(nproc)" -I {} sh -c ' \
	   header=$$1; \
	   out=$$(mktemp "$$CHECK_HEADERS_TMPDIR/out.XXXXXX"); \
	   printf "CHK  %s\n" "$$header" >"$$out"; \
	   if printf "#include \"%s\"\n" "$$header" | $(PREFIX)-gcc -fsyntax-only -x c++ $(CFLAGS) -fdiagnostics-color=always - >>"$$out" 2>&1; then \
	      rc=0; \
	   else \
	      rc=$$?; \
	   fi; \
	   flock "$$CHECK_HEADERS_TMPDIR/lock" cat "$$out"; \
	   rm -f "$$out"; \
	   exit "$$rc" \
	' sh {};