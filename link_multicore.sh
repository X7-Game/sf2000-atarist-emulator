#!/bin/bash
# Castaway multicore linker script for FrogUI
# Usage: ./link_multicore.sh [SF2000|GB300V2]

set -e

FROGGY_TYPE=${1:-SF2000}
CORE_NAME="castaway"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

echo "=== Linking Castaway for $FROGGY_TYPE (FrogUI) ==="

# Find toolchain
if [ -d "/opt/mips32-mti-elf/2019.09-03-2/bin" ]; then
    MIPS="/opt/mips32-mti-elf/2019.09-03-2/bin/mips-mti-elf-"
elif [ -d "/tmp/mips32-mti-elf/2019.09-03-2/bin" ]; then
    MIPS="/tmp/mips32-mti-elf/2019.09-03-2/bin/mips-mti-elf-"
else
    echo "ERROR: MIPS toolchain not found!"
    exit 1
fi

# Check for required files
if [ ! -f "${CORE_NAME}_libretro_sf2000.a" ]; then
    echo "ERROR: ${CORE_NAME}_libretro_sf2000.a not found!"
    exit 1
fi

if [ ! -f "core.ld" ]; then
    echo "ERROR: core.ld not found!"
    exit 1
fi

# Select platform-specific linker script
case "$FROGGY_TYPE" in
    SF2000)
        PLATFORM_LD="bisrv_08_03-core.ld"
        ;;
    GB300V2|GB300)
        PLATFORM_LD="bisrv_GB300_V2-core.ld"
        ;;
    *)
        echo "ERROR: Unknown platform $FROGGY_TYPE (use SF2000 or GB300V2)"
        exit 1
        ;;
esac

if [ ! -f "$PLATFORM_LD" ]; then
    echo "ERROR: $PLATFORM_LD not found!"
    exit 1
fi

# FrogUI multicore path - object files are in root directory
MULTICORE_DIR="/mnt/c/Temp_FrogUI/sf2000_multicore"

# Check for multicore object files (FrogUI keeps them in root)
MULTICORE_OBJS=""
for obj in core_api.o lib.o video_sf2000.o debug.o; do
    if [ -f "${MULTICORE_DIR}/${obj}" ]; then
        MULTICORE_OBJS="${MULTICORE_OBJS} ${MULTICORE_DIR}/${obj}"
    else
        echo "WARNING: ${obj} not found in ${MULTICORE_DIR}"
    fi
done

# Check for libretro-common.a
LIBRETRO_COMMON=""
if [ -f "libretro-common.a" ]; then
    LIBRETRO_COMMON="libretro-common.a"
elif [ -f "${MULTICORE_DIR}/libs/libretro-common/libretro-common.a" ]; then
    LIBRETRO_COMMON="${MULTICORE_DIR}/libs/libretro-common/libretro-common.a"
fi

echo "Platform: $FROGGY_TYPE"
echo "Platform LD: $PLATFORM_LD"
echo "Toolchain: $MIPS"
echo "Multicore: $MULTICORE_DIR"

# Link
echo "Linking..."
${MIPS}g++ -Wl,-Map=core.elf.map \
    -EL -march=mips32 -mtune=mips32 -msoft-float \
    -Wl,--gc-sections --static -z max-page-size=32 \
    -e __core_entry__ \
    -Tcore.ld \
    ${PLATFORM_LD} \
    -o core.elf \
    -Wl,--start-group \
    ${MULTICORE_OBJS} \
    ${CORE_NAME}_libretro_sf2000.a \
    ${LIBRETRO_COMMON} \
    -lc \
    -Wl,--end-group

# Convert to binary
echo "Creating binary..."
${MIPS}objcopy -O binary \
    -R .MIPS.abiflags \
    -R .note.gnu.build-id \
    -R ".rel*" \
    core.elf core_87000000

# Show result
ls -la core_87000000

echo ""
echo "=== Link complete! ==="
echo "Output: core_87000000"
