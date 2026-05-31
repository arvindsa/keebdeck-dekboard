#!/bin/bash
set -e

SERIAL="0026003F3335510C35383531"
BIN="build/keebdeck-keyboard-fw.bin"
PROGRAMMER="/home/arvind/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI"

cd "$(dirname "$0")"

make "$@"

echo ""
echo "Flashing..."
"$PROGRAMMER" -c port=SWD sn="$SERIAL" hardRst -w "$BIN" 0x08000000 -rst
echo "Done."
