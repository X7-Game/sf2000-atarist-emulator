#!/bin/bash
# Build script for Castaway SF2000

set -e

CORE_NAME="castaway"

echo "=== Building Castaway for SF2000 ==="

# Phase 1: Build libretro core static library
echo ""
echo "=== Phase 1: Building ${CORE_NAME}_libretro_sf2000.a ==="
# Clean without deleting linker .o files
make -f Makefile.libretro clean platform=sf2000
# Restore linker .o files if they were deleted
if [ -d "../AtariST_001/linker" ]; then
    cp ../AtariST_001/linker/*.o linker/ 2>/dev/null || true
fi
make -f Makefile.libretro platform=sf2000 -j4

# Check if library was created
if [ ! -f "${CORE_NAME}_libretro_sf2000.a" ]; then
    echo "ERROR: ${CORE_NAME}_libretro_sf2000.a not found!"
    exit 1
fi

echo ""
echo "=== Library built successfully! ==="
echo "Output: ${CORE_NAME}_libretro_sf2000.a"

# Phase 2: Link to SF2000 binary (if linker files are available)
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
LINKER_DIR="${SCRIPT_DIR}/linker"

if [ -d "$LINKER_DIR" ] && [ -f "$LINKER_DIR/core_api.o" ]; then
    echo ""
    echo "=== Phase 2: Linking to SF2000 binary ==="

    MIPS="/tmp/mips32-mti-elf/2019.09-03-2/bin/mips-mti-elf-"

    # Link command (same pattern as sf2000_multicore_official)
    ${MIPS}g++ -Wl,-Map=core.elf.map \
        -EL -march=mips32 -mtune=mips32 -msoft-float \
        -Wl,--gc-sections --static -z max-page-size=32 \
        -e __core_entry__ \
        -T${LINKER_DIR}/core.ld \
        ${LINKER_DIR}/bisrv_08_03-core.ld \
        -o core.elf \
        -Wl,--start-group \
        ${LINKER_DIR}/core_api.o \
        ${LINKER_DIR}/lib.o \
        ${LINKER_DIR}/video_sf2000.o \
        ${LINKER_DIR}/debug.o \
        ${CORE_NAME}_libretro_sf2000.a \
        ${LINKER_DIR}/libretro-common.a \
        -lc \
        -Wl,--end-group

    # Convert to binary
    ${MIPS}objcopy -O binary \
        -R .MIPS.abiflags \
        -R .note.gnu.build-id \
        -R ".rel*" \
        core.elf core_87000000

    # Show size
    ls -la core_87000000

    echo ""
    echo "=== Build complete! ==="
    echo "Output: core_87000000"
    echo ""
    echo "To install on SF2000:"
    echo "  1. Create folder: /cores/st/ on SD card"
    echo "  2. Copy core_87000000 to /cores/st/"
    echo "  3. Put tos.rom in /bios/ folder"
    echo "  4. Put .st or .msa disk images in /ROMS/ST/"
else
    echo ""
    echo "=== Linker files not found at $LINKER_DIR ==="
    echo "Required files: core_api.o, lib.o, video_sf2000.o, debug.o, core.ld, bisrv_08_03-core.ld, libretro-common.a"
    echo ""
    echo "Copy from sf2000_multicore_official:"
    echo "  cp /path/to/sf2000_multicore_official/{core_api.o,lib.o,video_sf2000.o,debug.o} linker/"
    echo "  cp /path/to/sf2000_multicore_official/{core.ld,bisrv_08_03-core.ld,libretro-common.a} linker/"
    echo ""
    echo "For now, only the static library was built."
fi
