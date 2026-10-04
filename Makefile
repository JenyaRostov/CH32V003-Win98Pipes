all : flash

TARGET:=src/main
TARGET_EXT:=cpp

BUILD_DIR := build

TARGET_MCU?=CH32V003
include ../ch32fun/ch32fun/ch32fun.mk
V := $(shell riscv64-unknown-elf-gcc -dumpversion)

CFLAGS += -Wall -Wextra -Wno-unused-parameter -DCPLUSPLUS -fno-exceptions -fno-rtti -std=c++20 -O1 -fconcepts-diagnostics-depth=3
CFLAGS += -isystem /usr/include/newlib/c++/$(V)/riscv64-unknown-elf/rv32e/ilp32e \
          -isystem /usr/include/newlib/c++/$(V)/riscv64-unknown-elf \
          -isystem /usr/include/newlib/c++/$(V)

flash : cv_flash
clean : cv_clean

view_macros:
	riscv64-unknown-elf-gcc -E src/pin.hpp $(CFLAGS) -o pin_expanded.hpp
view_assembly: CFLAGS := $(filter-out -flto,$(CFLAGS))
view_assembly:
	riscv64-unknown-elf-gcc $(CFLAGS) -S src/main.cpp -march=rv32ec -mabi=ilp32e -DINSPECTION_BUILD -fverbose-asm -g0 -o main.raw.s
	riscv64-unknown-elf-c++filt < main.raw.s > main.s

view_assembly_release: CFLAGS := $(filter-out -flto,$(CFLAGS))
view_assembly_release:
	riscv64-unknown-elf-gcc $(CFLAGS) -S src/main.cpp -march=rv32ec -mabi=ilp32e -fverbose-asm -g0 -o main.raw.s
	riscv64-unknown-elf-c++filt < main.raw.s > main.s
