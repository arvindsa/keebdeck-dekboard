# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Keebdeck is a custom mechanical keyboard PCB based on the **STM32U031C8Tx** (LQFP48, Cortex-M0+) with a **6-row × 13-column** switch matrix. The repo contains two sub-projects:

- `keebdeck-keyboard-pcb/` — KiCad 7 schematic and PCB layout
- `keebdeck-keyboard-fw/` — STM32CubeMX-generated firmware (GCC/Makefile)

## Firmware Build

All commands must be run from `keebdeck-keyboard-fw/`. Requires `arm-none-eabi-gcc` on PATH.

```bash
make          # build → produces build/keebdeck-keyboard-fw.{elf,hex,bin}
make clean    # remove build/
make DEBUG=0 OPT=-O2   # release build
```

Flash with ST-Link:
```bash
st-flash write build/keebdeck-keyboard-fw.bin 0x08000000
# or via OpenOCD:
openocd -f interface/stlink.cfg -f target/stm32u0x.cfg -c "program build/keebdeck-keyboard-fw.elf verify reset exit"
```

## Pin Map (from schematic)

| Signal | Pin | Direction |
|--------|-----|-----------|
| R0–R5 (rows) | PA7, PB0, PB1, PB2, PB10, PB11 | Output PP, no pull, default HIGH |
| C0–C12 (cols) | PC13, PC14, PC15, PA1, PA4, PA5, PA6, PB12, PB13, PB14, PB15, PA8, PA9 | Input, pull-down |
| WUP (wakeup) | PA0 | PWR_WKUP1, rising edge |
| LED | PA12 (remapped from PA10) | Output PP |
| USART2 TX/RX | PA2 / PA3 | AF7 |
| I2C SCL/SDA | PB6 / PB7 | AF (not yet configured) |
| INT | PB5 | Input (external interrupt, not yet configured) |
| SWD | PA13 / PA14 | Debug |

**Column wakeup path**: column lines → BAT54C dual Schottky (common cathode) → PA0 (PWR_WKUP1) with external pull-down. All rows must be driven HIGH before entering Stop/Standby so any keypress propagates through the switch → BAT54C → PA0.

## CubeMX (.ioc) Workflow

The `.ioc` file is at `keebdeck-keyboard-fw/keebdeck-keyboard-fw.ioc`. Re-generating from CubeMX overwrites everything **outside** `/* USER CODE BEGIN ... */` / `/* USER CODE END ... */` blocks — keep all custom logic inside those guards.

**Currently configured in CubeMX**: PA0 (WKUP1), PA2/PA3 (USART2), PA7 (GPIO Output), PA12 (LED), SWD. The full row/column matrix and I2C/INT pins are **not yet in the .ioc** — they need to be added manually in `MX_GPIO_Init()` inside the USER CODE guard, or added to CubeMX before the next re-generation.

## Clock & Power

- Clock: HSI 16 MHz, no PLL, Voltage Scale 2 (`PWR_REGULATOR_VOLTAGE_SCALE2`)
- SYSCLK = HCLK = PCLK1 = 16 MHz
- Intended use of Stop/Standby mode for low power between keypresses; wakeup via PA0 rising edge

## Architecture Notes

All source paths below are relative to `keebdeck-keyboard-fw/`:

- `Core/Src/main.c`: entry point — `SystemClock_Config()` then `MX_GPIO_Init()` then superloop. Keyboard scan logic goes in the `while(1)` USER CODE block.
- `Core/Src/stm32u0xx_it.c`: ISR stubs. Add EXTI/wakeup ISR here for interrupt-driven scanning.
- `Core/Inc/main.h`: pin label `#define`s live here (e.g. `LED_Pin`). Add row/column `#define`s here inside the USER CODE block so CubeMX re-generation doesn't wipe them.
- `Drivers/` contains ST HAL and CMSIS — do not edit.
- Linker script: `STM32U031xx_FLASH.ld` (64 KB flash, 16 KB RAM). Stack = 0x400, Heap = 0x200.

## ST-Link

STLINK-V3, USB ID `0483:374f`, serial `0026003F3335510C35383531`, firmware V3J16S1.

```bash
st-flash --serial 0026003F3335510C35383531 write build/keebdeck-keyboard-fw.bin 0x08000000
```
