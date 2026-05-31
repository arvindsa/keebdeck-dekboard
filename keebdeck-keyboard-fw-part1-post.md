# Keebdeck — Part 1 — Building a Custom Keyboard PCB and Getting the Firmware Off the Ground

I have a problem. My desk has three keyboards on it right now. One is a clunky membrane board I keep threatening to throw out, one is a tenkeyless I got from a friend that is slightly too good to discard, and one is a half-assembled prototype I wired myself and keep telling people is "almost done". I did not need a fourth keyboard. I made one anyway.

[IMG: Keebdeck PCB assembled on the desk]

The difference this time is that I designed the PCB myself from scratch — schematic, layout, everything. I called it Keebdeck. The name is a bit silly and I am keeping it.

## What is Keebdeck

Keebdeck is a 75% layout mechanical keyboard PCB built around the **STM32U031C8Tx**, an LQFP-48 Cortex-M0+ from ST's ultra-low-power U0 family. The switch matrix is **6 rows × 13 columns** — 78 positions, a few of which are intentionally left unpopulated to accommodate the layout shape.

The reason I picked the STM32U031 over the usual suspects (STM32F103, RP2040, etc.) is the Stop1 sleep mode. A keyboard spends most of its life doing nothing. The U031 can sit in Stop1 drawing single-digit microamps, wake the instant a key is pressed, scan the matrix, send the report, and go back to sleep. That tight power budget matters if you ever want to run this off a small LiPo — which is the plan for a future wireless revision.

The PCB also has a reset switch, a status LED, USART2 broken out for debug, and I2C header for a small OLED that I keep almost adding and then not adding.

[IMG: KiCad 3D render of the PCB]

## Hardware Overview

The matrix wiring follows a straightforward diode-per-key scheme (1N4148). Rows are outputs, columns are inputs with internal pull-downs. Driving one row HIGH at a time and reading the 13 column lines tells you which keys are pressed in that row. Scan all 6 rows in sequence and you have the full picture.

### Pin Assignment

| Signal | Pin | Function | Notes |
|--------|-----|----------|-------|
| R0 | PA7 | Row output | PP, no pull, default HIGH |
| R1 | PB0 | Row output | PP, no pull, default HIGH |
| R2 | PB1 | Row output | PP, no pull, default HIGH |
| R3 | PB2 | Row output | PP, no pull, default HIGH |
| R4 | PB10 | Row output | PP, no pull, default HIGH |
| R5 | PB11 | Row output | PP, no pull, default HIGH |
| C0–C2 | PC13–PC15 | Column input | Pull-down enabled |
| C3 | PA1 | Column input | Pull-down enabled |
| C4–C6 | PA4–PA6 | Column input | Pull-down enabled |
| C7–C10 | PB12–PB15 | Column input | Pull-down enabled |
| C11–C12 | PA8–PA9 | Column input | Pull-down enabled |
| WUP | PA0 | Wakeup input | EXTI rising edge,<br>PWR_WKUP1, ext. pull-down |
| LED | PA12 | LED output | Status indicator |
| TX/RX | PA2/PA3 | USART2 | 115200 8N1 debug |

The wakeup path is the interesting bit. All 6 row lines feed through a BAT54C dual Schottky (common-cathode pair) so any keypress — regardless of row — OR-combines onto a single line that connects to PA0 (PWR_WKUP1). Before entering Stop1, all rows are driven HIGH. The moment you press a key, the column rises through the diode, the BAT54C passes it to PA0, the EXTI fires, and the MCU wakes. No need to wake on every row in sequence — one pin does it all.

```mermaid
flowchart LR
    subgraph rows["Row outputs — all driven HIGH during Stop1"]
        R0 & R1 & R2 & R3 & R4 & R5
    end
    subgraph key["Per-key path"]
        direction TB
        SW["Key switch"]
        D["1N4148 diode"]
        SW --> D
    end
    BAT["BAT54C\nSchottky OR\n(common cathode)"]
    PA0["PA0\nPWR_WKUP1"]
    EXTI["EXTI0_1\nrising edge ISR"]
    WAKE["MCU exits\nStop1"]

    rows -->|"key pressed"| SW
    D --> BAT --> PA0 --> EXTI -->|"wakeup_edge = 1"| WAKE
```

[IMG: Schematic excerpt showing BAT54C wakeup OR circuit]

## Firmware Structure

The firmware is generated with STM32CubeMX (GCC/Makefile output) and built with `arm-none-eabi-gcc`. All custom logic lives inside `/* USER CODE BEGIN ... */` guards so it survives a CubeMX regeneration.

```
keebdeck-keyboard-fw/
├── keebdeck-keyboard-fw.ioc          ← CubeMX project (PA0, USART2, SWD, LED)
├── Makefile                           ← arm-none-eabi GCC build
├── flash.sh                           ← st-flash convenience wrapper
├── STM32U031xx_FLASH.ld               ← 64 KB flash, 16 KB RAM, stack 0x400
├── STM32U031xx_RAM.ld
├── startup_stm32u031xx.s              ← Reset handler, vector table
└── Core/
    ├── Inc/
    │   ├── main.h                     ← All Rx_Pin / Cx_Pin #defines live here
    │   ├── stm32u0xx_hal_conf.h       ← HAL module enable switches
    │   └── stm32u0xx_it.h
    └── Src/
        ├── main.c                     ← Entry point, matrix scan, Stop1 sleep
        ├── stm32u0xx_hal_msp.c        ← MspInit — peripheral clock enables
        ├── stm32u0xx_it.c             ← ISR stubs + EXTI0_1_IRQHandler
        ├── syscalls.c                 ← Newlib syscall stubs
        ├── sysmem.c                   ← Heap via sbrk
        └── system_stm32u0xx.c        ← SystemInit, SystemCoreClock
```

One important note: the full row/column matrix and the wakeup EXTI are **not** in the `.ioc` — CubeMX only knows about PA0, USART2, the LED, and SWD. Everything else is configured manually inside the `MX_GPIO_Init_2` USER CODE block. If you regenerate from CubeMX those sections are preserved, but you need to make sure the row/column clocks (`__HAL_RCC_GPIOB_CLK_ENABLE`, `__HAL_RCC_GPIOC_CLK_ENABLE`) are in the user block, not the generated section, or they will be wiped.

## How the Matrix Scan Works

The scan loop is a simple row-at-a-time approach. Each pass through the superloop services one row, then advances to the next. A full 6-row cycle therefore takes 6 loop iterations.

```mermaid
flowchart TD
    A["For each row r = 0..5"] --> B["Drive row r HIGH<br>all others LOW"]
    B --> C["HAL_Delay 1ms"]
    C --> D["Read columns C0-C12"]
    D --> E["For each column col"]
    E --> F{raw != <br>key_state}
    F -->|Yes| G["key_count++"]
    G --> H{count >= 5}
    H -->|Yes| I["Update key_state<br>reset count"]
    I --> J["UART: transmit key"]
    J --> K["Next column"]
    H -->|No| K
    F -->|No| L["reset key_count"]
    L --> M{key held<br>> 500ms}
    M -->|Yes| N["UART: repeat event"]
    N --> K
    M -->|No| K
    K -->|more cols| E
    K -->|all cols done| O["Next row<br>r = r+1 mod 6"]
    O --> P{r=0 AND<br>idle > 5s}
    P -->|Yes| Q["Enter Stop1 sleep"]
    P -->|No| A
    Q --> A
```

```c
/* Drive only row r HIGH, all others LOW */
for (int i = 0; i < 6; i++)
    HAL_GPIO_WritePin(row_ports[i], row_pins[i], (i == r) ? GPIO_PIN_SET : GPIO_PIN_RESET);

HAL_Delay(1); /* settle */

/* Read all 13 columns */
uint8_t c[13];
c[0]  = HAL_GPIO_ReadPin(C0_GPIO_Port,  C0_Pin)  ? 1 : 0;
/* ... c[1] through c[12] similarly ... */
```

For each key position, debounce runs as a counter: the raw signal has to agree for `DEBOUNCE_COUNT` (5) consecutive reads before the state is accepted. Once stable, a key-press fires a USART2 print of the key name. Key-held repeat fires after `REPEAT_DELAY_MS` (500 ms) and then every `REPEAT_RATE_MS` (50 ms).

```mermaid
stateDiagram-v2
    [*] --> Up
    Up --> DebouncingPress: raw = 1\ncount++
    DebouncingPress --> Up: raw flips back\ncount reset
    DebouncingPress --> Down: count ≥ 5\nfire PRESS event → UART

    Down --> DebouncingRelease: raw = 0\ncount++
    DebouncingRelease --> Down: raw flips back\ncount reset
    DebouncingRelease --> Up: count ≥ 5\n(key released)

    Down --> Repeat: held > 500 ms
    Repeat --> Repeat: every 50 ms\nfire REPEAT event → UART
    Repeat --> DebouncingRelease: raw = 0\ncount++
```

```c
if (c[col] != key_state[r][col])
{
    if (++key_count[r][col] >= DEBOUNCE_COUNT)
    {
        key_state[r][col] = c[col];
        key_count[r][col] = 0;
        if (c[col])
        {
            /* key pressed — log it */
            char buf[16];
            int len = snprintf(buf, sizeof(buf), "%s\r\n", keymap[r][col]);
            HAL_UART_Transmit(&huart2, (uint8_t *)buf, len, 50);
        }
    }
}
```

The keymap is a 6×13 array of string pointers with `NULL` for unpopulated positions:

```c
static const char * const keymap[6][13] = {
  /* R0 */ {NULL,   "Esc", "Sq",   "Tri",  "Crs",  NULL,  NULL,  NULL,  "Circ","Spade","Diam","BS",  NULL  },
  /* R1 */ {"~",    "1",   "2",    "3",    "4",    "5",   "6",   "7",   "8",   "9",   "0",   "-",   "="   },
  /* R2 */ {"Tab",  "Q",   "W",    "E",    "R",    "T",   "Y",   "U",   "I",   "O",   "P",   "[",   "]"   },
  /* R3 */ {"Fn",   "A",   "S",    "D",    "F",    "G",   "H",   "J",   "K",   "L",   ";",   "'",   "Ent" },
  /* R4 */ {"LSft", "Z",   "X",    "C",    "V",    "B",   "N",   "M",   ",",   ".",   "/",   "Up",  "RSft"},
  /* R5 */ {"LCtl", "Styl","LAlt", "\\",   "Spc",  NULL,  "Spc", "Spc", NULL,  "RAlt","Left","Down","Rght"},
};
```

R0 has a few gaming-style symbol keys (the square, triangle, cross, circle, spade, diamond set) because I had vacant positions and thought it would be funny. It is a little funny.

## Stop1 Sleep and Wakeup

```mermaid
flowchart TD
    Scan["Matrix scan\n6 rows × 13 cols"]
    Active{{"Key activity\nwithin 5 s?"}}
    RowsHigh["Drive all 6 rows HIGH\narm wakeup path"]
    Settle["HAL_Delay(10 ms)\nflush row-HIGH transients"]
    Clear["Clear EXTI + NVIC pending bits\nprevent false wakeup"]
    Suspend["HAL_SuspendTick()\nstop SysTick — prevents WFI bypass"]
    WFI["HAL_PWREx_EnterSTOP1Mode(WFI)\nHSI stopped, single-digit µA"]
    Clock["SystemClock_Config()\nrestore HSI 16 MHz"]
    Resume["HAL_ResumeTick()\ntransmit 'W' over UART"]
    Prime["memset key_count to DEBOUNCE_COUNT-1\nwakeup key fires on first scan"]

    Scan --> Active
    Active -->|yes| Scan
    Active -->|no| RowsHigh --> Settle --> Clear --> Suspend --> WFI
    WFI -->|"PA0 EXTI rising edge"| Clock --> Resume --> Prime --> Scan
```

After 5 seconds of no key activity, the firmware puts the MCU into Stop1 mode. Before sleeping, all rows are driven HIGH — this is what arms the wakeup path through the BAT54C. A 10 ms settle delay flushes any transient that might have been captured during the row-HIGH transition, then both the EXTI pending bit and the NVIC pending bit are cleared so a glitch can't cause an immediate false wakeup:

```c
HAL_Delay(10);
wakeup_edge = 0;
__HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_0);
NVIC_ClearPendingIRQ(EXTI0_1_IRQn);
```

One gotcha: on Cortex-M0+, a pending SysTick interrupt will cause WFI to return immediately without entering Stop1 at all. HAL_SuspendTick() takes care of this:

```c
HAL_SuspendTick();
HAL_PWREx_EnterSTOP1Mode(PWR_STOPENTRY_WFI);

/* --- wakes here on PA0 EXTI --- */
SystemClock_Config();   /* restore HSI 16 MHz — Stop1 kills the clock */
HAL_ResumeTick();
```

HSI is stopped in Stop1, so `SystemClock_Config()` must be called after wakeup to restore the 16 MHz clock before any HAL function that needs SysTick timing is used (including `HAL_UART_Transmit`). I learned this the hard way when the UART came back as garbage after the first wakeup.

After wakeup, the debounce counters are primed to `DEBOUNCE_COUNT - 1` so the key that triggered the wakeup registers on the very first scan pass rather than sitting through 5 more cycles of debounce while still held:

```c
memset(key_count, DEBOUNCE_COUNT - 1, sizeof(key_count));
```

## Building and Flashing

Build from inside `keebdeck-keyboard-fw/`:

```bash
make            # debug build → build/keebdeck-keyboard-fw.{elf,hex,bin}
make DEBUG=0 OPT=-O2   # release
```

Flash with the STLINK-V3 on-board:

```bash
st-flash --serial 0026003F3335510C35383531 write build/keebdeck-keyboard-fw.bin 0x08000000
```

Or via OpenOCD if you prefer:

```bash
openocd -f interface/stlink.cfg -f target/stm32u0x.cfg \
        -c "program build/keebdeck-keyboard-fw.elf verify reset exit"
```

For a quick verify, open a serial monitor at 115200 8N1 on the USART2 port. You should see `B` on boot. Pressing a key prints its name. Sleeping prints `Sleeping...`, waking prints `W`.

[IMG: Serial terminal showing keypress output]

## What is Next

The firmware right now outputs key names over UART — it is essentially a debug probe for the matrix, not yet a real USB HID keyboard. The next step is wiring up USB HID using the STM32U031's USB full-speed peripheral so the keyboard actually shows up as a device on the host. After that, I want to move the keymap into flash and expose a simple protocol over USB for remapping keys without reflashing.

The PCB revision also needs a few tweaks — I need to bring out I2C properly for an OLED header, and I want to look at whether the BAT54C placement is optimal for the wakeup path impedance. More on that in Part 2.
