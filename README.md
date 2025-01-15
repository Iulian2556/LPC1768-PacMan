# Pac-Man on ARM Cortex-M3 (LandTiger LPC1768)

A bare-metal, interrupt-driven implementation of the classic arcade game Pac-Man developed in C and ARM assembly for the LandTiger LPC1768 development board (NXP LPC1768 microcontroller). The firmware features an interrupt-driven real-time architecture, hardware peripheral integration (TFT GLCD, 5-way joystick, hardware timers, RIT, DAC audio synthesis, and CAN bus telemetry), and an A* (A-Star) heuristic search algorithm with an indexed min-heap priority queue running directly on microcontroller hardware.

## Tech Stack

- **Target Architecture:** ARM Cortex-M3 (NXP LPC1768, 100 MHz, 512 KB Flash, 64 KB SRAM)
- **Programming Languages:** C (C99), ARM Assembly (Thumb-2 startup and WFI primitives)
- **Development Environment:** Keil MDK-ARM (uVision5), ARM Compiler (armclang / Armcc)
- **Hardware Peripherals:**
  - 3.2-inch Color TFT LCD (GLCD SPFD5408 / ILI9325, 240x320 pixels)
  - Repetitive Interrupt Timer (RIT) for joystick polling and button debouncing
  - Dual 32-bit General Purpose Timers (LPC_TIM0, LPC_TIM1)
  - High-frequency Timer (LPC_TIM2) driving 10-bit Digital-to-Analog Converter (DAC) for audio synthesis
  - Controller Area Network (CAN1 / CAN2) for inter-board game telemetry
  - 5-way digital joystick and External Interrupt buttons (EINT0 / KEY0)
  - Power Control (PCON) using Wait-For-Interrupt (`wfi`) low-power idle sleep

## System Architecture

The project avoids busy-waiting loops in the main thread. The `main()` routine initializes the hardware peripherals, seeds system timers, sets the power management registers to sleep-on-idle mode, and transfers execution to an infinite event-driven sleep loop:

```c
while (1) {
    __ASM("wfi");
}
```

All game execution, rendering, input handling, audio playback, and communication are driven entirely by nested vectored interrupt handlers:

- **Input & Debouncing (RIT IRQ):** Fires every 50 ms to sample the 5-way joystick pins (P1.26 - P1.29) and pushbuttons (P2.10). Eliminates mechanical bounce and registers directional inputs.
- **Game Physics & Rendering (Timer 0 IRQ):** Executes game ticks, updates Pac-Man coordinates, invokes the Ghost AI pathfinding engine, manages collision detection, and refreshes the LCD display buffer incrementally.
- **Game Countdown & Telemetry (Timer 1 IRQ):** Operates on a 1 Hz match interrupt to decrement the global game timer and broadcast game status over the CAN bus.
- **Audio Synthesizer (Timer 2 IRQ):** Modulates the 10-bit hardware DAC by stepping through a precomputed sine lookup table (`SinTable`), synthesizing distinct polyphonic frequencies and durations for classic arcade sound effects.
- **Inter-board Telemetry (CAN IRQ):** Processes incoming and outgoing CAN frames for multi-device score, lives, and state synchronization.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="img/architecture.dark.png">
    <img src="img/architecture.png" alt="Pac-Man Bare-Metal LPC1768 Firmware Architecture" width="100%">
  </picture>
</p>

## Hardware Target & Peripherals

### Memory-Mapped Peripheral Interfaces

| Peripheral | Controller Registers | Configuration & Role |
| :--- | :--- | :--- |
| **GLCD (Color LCD)** | 16-bit Parallel Bus | Renders the 31x28 grid maze, sprites, pills, score, and live countdown timer on a 240x320 display. |
| **RIT** | `LPC_RIT` | Configured with `0x004C4B40` (50 ms tick at 100 MHz clock) for joystick and button debounce. |
| **Timer 0** | `LPC_TIM0` | Match Register 0 drives the periodic movement tick for Pac-Man and Ghost entities. |
| **Timer 1** | `LPC_TIM1` | Match Register 0 configured with `0x017D7840` (1 second tick at 25 MHz peripheral clock) for countdown. |
| **Timer 2 & DAC** | `LPC_TIM2`, `LPC_DAC` | Generates analog waveforms via `LPC_DAC->DACR` using a 45-sample sinusoidal lookup table. |
| **CAN Bus** | `LPC_CAN1`, `LPC_CAN2` | Transmits 4-byte telemetry frames (countdown time, lives, 16-bit score) across CAN nodes. |
| **Entropy Harvesting** | `LPC_TIM0`, `LPC_TIM1`, `LPC_RIT` | Harvests hardware entropy on user button press: `seed = TIM0->TC ^ (TIM1->TC << 13) ^ (RIT->RICOUNTER << 7)`. |

## Ghost AI & Pathfinding Algorithm

Ghost navigation (Blinky) is governed by a full A* (A-Star) heuristic search implementation optimized for constrained embedded memory:

1. **Dual Ghost Modes:**
   - **Chase Mode:** Heuristic distance $h(n) = |r_{ghost} - r_{pacman}| + |c_{ghost} - c_{pacman}|$ guides the ghost along the shortest Manhattan trajectory toward Pac-Man.
   - **Frightened Mode:** When Pac-Man consumes a Power Pill, the ghost calculates the farthest maze corner from Pac-Man and routes away from the player.
2. **Indexed Priority Queue (Min-Heap):**
   - Implemented via a flat array min-heap with an indirect mapping array `qp` and element array `A`.
   - Supports insertion, min-extraction, and priority update (`PQ_changeIP`) in $\mathcal{O}(\log N)$ time, preventing dynamic memory allocation (`malloc`) during game execution.
3. **Maze Wrapping:** Handles horizontal teleport tunnels (cells tagged 'L' and 'R') allowing seamless wraparound transitions across screen boundaries.

## Audio Synthesis Engine

Sound effects are synthesized in software and converted to analog audio via the LPC1768 on-chip DAC:

- Defined melodies and sound cues: `Intro`, `Chomp`, `Death`, `EatGhost`, and `ExtraPac`.
- Each note is specified with its base frequency divisor (`NOTE_B4`, `NOTE_FS5`, etc.) and rhythmic duration (`time_semicroma`, `time_croma`, `time_biscroma`).
- Timer 2 modulates the DAC voltage level across 45 discrete sine levels to output smooth analog audio to the onboard speaker.

## Setup & Installation

### Prerequisites

- **Keil MDK-ARM uVision 5** (version 5.25 or later recommended).
- **ARM Cortex-M Software Development Kit (CMSIS Core)** support for NXP LPC1700 series devices.
- Hardware Target: **LandTiger LPC1768 Development Board** with 3.2" TFT LCD, or the integrated Keil uVision LPC1768 simulation environment.

### Building & Running

1. Clone the repository:

   ```bash
   git clone https://github.com/Iulian2556/LPC1768-PacMan.git
   cd LPC1768-PacMan
   ```

2. Open Keil uVision5.
3. Open the project file:

   ```text
   sample.uvprojx
   ```

4. Select the build target:
   - `LandTiger_LPC1768 (release)` for deployment to physical hardware via ULINK / J-Link / CMSIS-DAP debugger.
   - `SW_DEBUG` for execution inside the Keil software logic analyzer and GLCD simulator.
5. Build the project:
   - Click **Project -> Build Target** (or press `F7`).
6. Flash and Debug:
   - Connect the LandTiger board via USB/JTAG.
   - Click **Debug -> Start/Stop Debug Session** (or press `Ctrl + F5`).
   - Press **Run** (`F5`) to start firmware execution.

### Controls

- **KEY0 (P2.10):** Start game, initialize randomized hardware seed, restart upon game over.
- **Joystick (P1.26 - P1.29):** Navigate Pac-Man (Up, Down, Left, Right).
