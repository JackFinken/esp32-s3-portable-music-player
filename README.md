# ESP32-S3 Portable Music Player

**Custom hardware • Embedded firmware • Low-noise mixed-signal design**

A battery-powered digital audio player built around an ESP32-S3 and a custom four-layer PCB, designed for portable listening through wired headphones.

**V1: assembled and successfully operated | V2: in development**

## Why I built it

I enjoy listening to music and wanted to build a dedicated portable player capable of handling high-bit-depth, lossless audio files such as FLAC, with a responsive interface and clean headphone output. Rather than assembling a collection of breakout boards, I wanted to integrate the entire system onto a single PCB and develop the firmware that ties it together.

High-quality wireless audio was an initial goal, but the ESP32-S3 does not support Bluetooth Classic audio (A2DP). I therefore focused V1 on wired playback rather than compromising the audio path or adding a separate Bluetooth subsystem.

## System architecture

```mermaid
flowchart LR
    SD[microSD] -->|4-bit SDMMC| MCU[ESP32-S3]
    MCU -->|I2S| DAC[PCM5102A DAC]
    DAC --> AMP[TPA6132A2 headphone amplifier]
    AMP --> HP[3.5 mm headphones]
    MCU -->|SPI| LCD[TFT display]
    CTRL[Physical controls] --> MCU
    GPIO[MCP23008 GPIO expander] <-->|I2C| MCU
    FG[MAX17048 fuel gauge] <-->|I2C| MCU
```

```mermaid
flowchart LR
    USB[USB-C] --> CHG[BQ24075 charger / power path]
    BAT[Single-cell Li-ion battery] <--> CHG
    CHG --> REG[TPS63070 buck-boost]
    REG --> MAIN[3.3 V main rail]
    MAIN --> MCU[Digital electronics]
    MAIN --> F1[Ferrite filtering]
    F1 --> AUDIO[Audio power]
    MAIN --> F2[Ferrite filtering]
    F2 --> SD[microSD power]
    BAT --> FG[MAX17048 fuel gauge]
```

## Hardware

| Subsystem | Component | Role |
| --- | --- | --- |
| Processing | ESP32-S3-WROOM-1-N16R8 | Dual-core MCU with 16 MB flash and 8 MB PSRAM |
| Digital-to-analog conversion | PCM5102A | Stereo I2S audio DAC |
| Headphone output | TPA6132A2 | Dedicated stereo headphone amplifier |
| Storage | Molex 5025700893 microSD connector | Removable local music library |
| Charging and power path | BQ24075 | Single-cell lithium battery charging and system power management |
| Voltage regulation | TPS63070 | Regulated 3.3 V supply across the battery discharge range |
| Battery monitoring | MAX17048 | Battery state-of-charge estimation |
| GPIO expansion | MCP23008T-E/SS | Additional I/O over I2C |
| User interface | TFT display, rotary encoder and buttons | Local navigation and playback controls |
| USB | USB-C + TPD4E05U06DQAR | Charging, programming/debug and ESD protection |
| PCB | 50 × 110 mm, 1.6 mm, four layers | Integrated power, digital and analog circuitry |

### Designing for low noise

Clean headphone audio was a central design requirement. Switching regulators, digital interfaces and storage activity can introduce interference into sensitive analog circuitry, particularly when they share a compact board.

I placed the DAC and headphone amplifier away from the buck-boost converter and its inductor, used ferrite-bead filtering on the audio (L2, 600 Ω nominal impedance) and microSD (L3, 220 Ω nominal impedance) power branches, and included local decoupling close to the IC supply pins. The four-layer stackup uses dedicated ground and power layers with signal routing primarily on the outer layers. A continuous ground reference, controlled return paths, compact switching-current loops, and antenna clearance were layout considerations.

These choices were intended to minimize audible interference while maintaining a compact design. They are design measures, not a claim of independently measured noise-floor or distortion performance.

## Firmware

The V1 firmware was developed in C and C++ using ESP-IDF 5.5.3. The September 23, 2026 snapshot implements FLAC playback using microFLAC 0.2.0, recursive microSD library scanning (up to 128 tracks), 32-bit PCM over I2S, dynamic sample-rate configuration, software volume control, and DAC/amplifier mute sequencing.

The interface uses a custom framebuffer on a 240 × 320 ST7789 display, physical buttons and an ANO encoder on a dedicated Seesaw I2C interface. FreeRTOS playback tasks, USB serial diagnostics, a test-tone generator and explicit PSRAM/internal memory allocation support bring-up and debugging.

This firmware snapshot supports FLAC, not MP3 or WAV decoding. Battery monitoring is a hardware feature; MAX17048 communication is not implemented in this snapshot. See [firmware documentation](firmware/README.md) for source availability and build status.

## Bring-up and debugging

V1 was fabricated, hand-assembled, programmed and brought up as a fully functional music player. The power system, microcontroller, storage, display/control interfaces and audio path were integrated into a working build.

During early playback testing, I encountered audible noise. Given the mixed-signal design, I initially investigated the hardware using an oscilloscope. The eventual cause was an error in how I had allocated PSRAM in firmware, rather than the analog layout or power circuitry. After correcting the memory allocation, the observed audible noise disappeared.

This was an important lesson in debugging embedded systems: a symptom at the analog output can originate in software, and investigating the complete signal chain is more useful than assuming the most obvious subsystem is responsible.

## Lessons from V1 and the next revision

Although V1 successfully operated, the physical design exposed several areas for improvement. The display connector orientation was incorrect for the intended mechanical arrangement, the buttons were not ideal for the enclosure, and some hand-soldered components presented assembly and reliability issues.

V2 is a separate design iteration focused on improving assembly, usability and audio performance without losing what worked in V1. Planned changes include:

- More compact hardware and improved display connector orientation.
- Better physical controls, silkscreen and accessible test points.
- Improved power isolation and hardware audio muting.
- A revised audio stage using the ES9219Q DAC/headphone amplifier, with a dedicated low-noise supply.
- Greater storage flexibility and improved wireless options, subject to Bluetooth audio compatibility.

See [V2 roadmap](docs/v2-roadmap.md) for the distinction between proposed and implemented features.

## Repository contents

| Path | Contents |
| --- | --- |
| [docs/hardware.md](docs/hardware.md) | V1 hardware and PCB design notes |
| [docs/bring-up.md](docs/bring-up.md) | Debugging experience and validation status |
| [docs/v2-roadmap.md](docs/v2-roadmap.md) | Planned next-revision improvements |
| [hardware/](hardware/) | Publication status for KiCad source and manufacturing files |
| [firmware/](firmware/) | V1 ESP-IDF firmware and build information |
| [media/](media/) | Location for real board photographs and renders |

This repository documents the working V1 prototype. The supplied KiCad archive confirms the component selections, board dimensions and four-layer layout. The prepared schematic, PCB sources, manufacturing exports and CAD renders are pending upload; physical prototype photographs are also pending. See the linked firmware directory for its current publication and validation status. No instrumented audio-performance measurements are claimed.

## Author

Jack Finken — Computer and Electrical Engineering student

Personal engineering project combining PCB design, mixed-signal electronics, power management, embedded software and hands-on hardware debugging.
