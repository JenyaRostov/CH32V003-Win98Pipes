# Win98-style Pipes screensaver for the CH32V003
A 3D screensaver inspired by Windows 98's Pipes. It runs at 48 MHz
on a CH32V003 and drives a 160 × 128 ST7735S display over SPI.
The firmware uses about ~16088 bytes of FLASH. The .bss and .data sections occupy 1400 bytes of CH32V003's 2048 bytes of SRAM. Peak stack usage is ~600 bytes (according to static analysis and stack guard analysis) along the rendering path, totaling ~2000 bytes of RAM usage

https://github.com/user-attachments/assets/11d7fd62-cc75-42c0-bb03-7ad7c00767ea

The screensaver itself features:
1. A 10x10x10 3D grid
2. Up to 4 concurrently running pipes
3. Full 3D math and projection with fixed point numbers, along with some simple 3D shading
4. Fixed camera angle, automatic reset with a cool animation when all pipes are terminated
5. Randomized seed with entropy from ADC on every reset
6. Runs on a 128x160 in landscape mode screen by default

The project itself also comes with a custom fully templated and compile time optimized **HAL**, mostly for learning purposes:
* Hardware and software implementations of **UART** and **SPI**
* **DMA**, **TIM2**
* Simple to use and add hardware register definitions (as can be seen in regs.hpp)
* And a bunch more!

# Building and running
The project itself runs on a CH32V003F4P6 dev board, so the following schematic will be for that.
Following diagram also assumes default SPI configuration (hardware with no remapping)

Before doing all that you must connect a programmer to the CH32V003 with a SWDIO wire to upload the code. Power can be delivered either through the programmer or usb-c port on the board. Keep in mind that this board can only be programmed with a programmer!

1. Clone the repo with submodules:
```
git clone --recurse-submodules https://github.com/JenyaRostov/CH32V003-Win98Pipes.git
```
2. Download the dependencies (Ubuntu 26.04 in this case, taken from [ch32fun's wiki](https://github.com/cnlohr/ch32fun/wiki/Installation))
```
sudo apt-get update
sudo apt-get install -y software-properties-common 
sudo add-apt-repository universe
sudo apt-get install build-essential libnewlib-dev gcc-riscv64-unknown-elf libusb-1.0-0-dev libudev-dev gdb-multiarch libstdc++-riscv64-unknown-elf-dev
```
3. Run the tile info pregeneration
```
cd CH32V003-Win98Pipes
make generate_pipe_tiles
```
4. Flash the microcontroller
```
make all
```
<img width="865" height="419" alt="connecting_diagram" src="https://github.com/user-attachments/assets/47d1d2a3-0b29-49c2-a4c3-0eb75cc0612c" />

# Configuring
All pins can be configured in peripheral_config.hpp. Screensaver related configs are in screensaver_config.hpp

# Technical details
The screensaver stores all necessary metadata by using a 10x10x10 grid, with 6 bits per cell (750 bytes of SRAM in total). 3 bits are for node type (none, sphere joint or one of the straight segments) and 3 bits are for color index (8 possible colors).
All rendering math is done using Q18.14 fixed point numbers. Even though CH32V003 does not have hardware multiplication 48MHz compensates for that quite well
Rendering is done with a set size screen tile (with default settings it's a 23x16 u8 tile, 368 bytes of SRAM + totalArea / 8 bytes bit-packed foreground mask helper buffer)
Render pipeline is as follows:
1. Generate tile data with generate_pipe_tiles. The algorithm goes through each cell on the grid and renders every possible node type. It then records the max AABB of that cell as (left, right) u16 components (top and bottom are stored separately. Because as X increases on every depth slice top and bottom change only by +- 1px, so that information is cached per every depth slice massively reducing flash size)
This step uses exactly the same rendering algorithm as runtime (all Render:: functions are marked as constexpr and the work is done with MeasuringRenderer class)
Maximum tile size of all cells is then recorded as final tile area.
2. When rendering new cell, first draw its background and foreground cells into workTile. During that pass depth buffer is also filled (1 - foreground, 0 - background).
Only cells that are occluded by the target OR are occluding the target are drawn. This is done by a runtime frustum cull with the constexpr data from before with traceCubes function
When this is done workTile is filled by the target's foreground and background pixels, along with foreground mask metadata
3. Draw the target node (no rendering is done over the foreground pixels)
4. Flush into SPI. workTile stores a single byte per pixel (5 bit brightness, 3 bit color index which is then sampled from the color grid object and multiplied by brightness)
Biggest challenge here is conserving stack space due to ram being so tiny. That's why a lot of functions are marked as NO_INLINE and so many of them are split into NO_INLINE helper functions to avoid stack pinning
Flash size savings are done by using FastIVec3 class (12 bytes of x,y,z components as opposed to only 3 bytes)
This approach eliminates lots of stack spilling and allows the compiler to do 4 byte-aligned loads and stores, at the cost of some RAM
