all : flash

TARGET:=src/main
TARGET_EXT:=cpp

BUILD_DIR := build

TARGET_MCU?=CH32V003
ADDITIONAL_C_FILES += ch32fun.o
ADDITIONAL_C_FILES += pipes_tile_data.o

ALL_CPP_SRCS := src/main.cpp $(ADDITIONAL_C_FILES)
ASM_FILES    := $(ALL_CPP_SRCS:.cpp=.s)
SYSTEM_C :=
LDFLAGS += -Wl,--no-check-sections #TODO REMOVE
LDFLAGS += -Wl,--noinhibit-exec #Makes it so .elf is generated even with errors
LDFLAGS += -Wl,--cref #TODO REMOVE
include ../ch32fun/ch32fun/ch32fun.mk
V := $(shell riscv64-unknown-elf-gcc -dumpversion)

#CFLAGS := $(filter-out -flto,$(CFLAGS)) #TODO: REMOVE

CFLAGS += -Wall -Wextra -Wno-unused-parameter -DCPLUSPLUS -fno-exceptions -fno-rtti -std=c++20 -O1 -fconcepts-diagnostics-depth=1
CFLAGS += -isystem /usr/include/newlib/c++/$(V)/riscv64-unknown-elf/rv32e/ilp32e \
          -isystem /usr/include/newlib/c++/$(V)/riscv64-unknown-elf \
          -isystem /usr/include/newlib/c++/$(V)
#CFLAGS += -ftime-report
CFLAGS += -fstack-usage
CFLAGS += -gdwarf-4 -fvar-tracking -fvar-tracking-assignments -gvariable-location-views
CFLAGS += -includesrc/pch.hpp

PCH_HDR = src/pch.hpp
PCH_GCH = src/pch.hpp.gch

build all : $(PCH_GCH)
$(PCH_GCH): $(PCH_HDR)
	riscv64-unknown-elf-gcc $(CFLAGS) -x c++-header $< -o $@

#riscv64-unknown-elf-gcc -march=rv32ec -mabi=ilp32e -std=c++20 -x c++-header $< -o $@

HEADERS := $(shell find src -name "*.hpp")

CHECK_DIR := build/check_headers

$(CHECK_DIR):
	@mkdir -p $(CHECK_DIR)
flash : cv_flash
clean : cv_clean

build all : ch32fun.o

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

tile_area_extractor:
	g++ -std=c++20 -o src/pipe_metadata_gen/tile_area_extractor src/pipe_metadata_gen/tile_area_extractor.cpp pipes_tile_data_host.o
	src/pipe_metadata_gen/tile_area_extractor src/pipe_metadata_gen/tile_size.inc

generate_pipe_tiles: CFLAGS := $(filter-out -flto -includesrc/pch.hpp,$(CFLAGS))
generate_pipe_tiles:
	$(PREFIX)-gcc -c -o pipes_tile_data.o src/pipes_tile_data.cpp $(CFLAGS)
	g++ -std=c++20 -c -o pipes_tile_data_host.o src/pipes_tile_data.cpp
	$(MAKE) tile_area_extractor


TILE_SIZE_FILE := src/pipe_metadata_gen/tile_size.inc

$(TILE_SIZE_FILE):
	@echo "Creating default tile_size.inc"
	@printf "constexpr static u32 kTileArea = 0;\nconstexpr static u32 kTileWidth = 0;\nconstexpr static u32 kTileHeight = 0;\n" > $@
build generate_pipe_tiles: $(TILE_SIZE_FILE)
