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
    SD[microSD] -->|SD interface| MCU[ESP32-S3]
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
| Storage | microSD | Removable local music library |
| Charging and power path | BQ24075 | Single-cell lithium battery charging and system power management |
| Voltage regulation | TPS63070 | Regulated 3.3 V supply across the battery discharge range |
| Battery monitoring | MAX17048 | Battery state-of-charge estimation |
| GPIO expansion | MCP23008 | Additional I/O over I2C |
| User interface | TFT display, rotary encoder and buttons | Local navigation and playback controls |
| USB | USB-C | Charging and programming/debug interface |
| PCB | 50 × 110 mm, four layers | Integrated power, digital and analog circuitry |

### Designing for low noise

Clean headphone audio was a central design requirement. Switching regulators, digital interfaces and storage activity can introduce interference into sensitive analog circuitry, particularly when they share a compact board.

I placed the DAC and headphone amplifier away from the buck-boost converter and its inductor, used ferrite-bead filtering on the audio and microSD power branches, and included local decoupling close to the IC supply pins. The four-layer stackup uses dedicated ground and power layers with signal routing primarily on the outer layers. A continuous ground reference, controlled return paths, compact switching-current loops, ground stitching and antenna clearance were important layout considerations.

These choices were intended to minimize audible interference while maintaining a compact design. They are design measures, not a claim of independently measured noise-floor or distortion performance.

## Firmware

The firmware was developed in C using ESP-IDF. It integrates local music storage, audio decoding, I2S output, display rendering, physical controls and battery monitoring. The ESP32-S3's external PSRAM provides additional memory for application buffers and the user interface.

The playback architecture reads audio from microSD, decodes it into PCM samples and streams those samples over I2S to the external DAC and headphone amplifier. The goal is to keep audio delivery stable while handling display updates and user input.

## Bring-up and debugging

V1 was fabricated, hand-assembled, programmed and brought up as a fully functional music player. The power system, microcontroller, storage, display/control interfaces and audio path were integrated into a working build.

During early playback testing, I encountered audible noise. Given the mixed-signal design, I initially investigated the hardware using an oscilloscope. The eventual cause was an error in how I had allocated PSRAM in firmware, rather than the analog layout or power circuitry. After correcting the memory allocation, the observed audible noise disappeared.

This was an important lesson in debugging embedded systems: a symptom at the analog output can originate in software, and investigating the complete signal chain is more useful than assuming the most obvious subsystem is responsible.

## Lessons from V1 and the next revision

Although V1 successfully operated, the physical design exposed several areas for improvement. The display connector orientation was incorrect for the intended mechanical arrangement, the buttons were not ideal for the enclosure, and some pads were damaged during hand soldering and rework. These issues later left parts of the prototype nonfunctional.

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
| [firmware/](firmware/) | Publication status for the verified ESP-IDF project |
| [media/](media/) | Location for real board photographs and renders |

This repository documents the working V1 prototype. The final as-built schematic, PCB source, firmware revision and original photographs have not yet been uploaded here; older development files are deliberately excluded until the final versions are identified. No benchmark measurements or build instructions are claimed without supporting files.

## Author

Jack Finken — Computer and Electrical Engineering student

Personal engineering project combining PCB design, mixed-signal electronics, power management, embedded software and hands-on hardware debugging.
