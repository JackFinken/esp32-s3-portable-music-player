# ESP32-S3 Portable Music Player

A portable music player that I designed and built from scratch using an ESP32-S3 and a custom four-layer PCB. It plays lossless FLAC files from a microSD card through wired headphones.

**Current status:** I built and tested a fully working V1 prototype. I'm now working on V2.

| Front of PCB | Back of PCB |
| --- | --- |
| ![Front of the PCB](media/PCBFRONT.png) | ![Back of the PCB](media/PCBREAR.png) |

*KiCad renders of my V1 board. See the [design gallery](media/README.md) for the layout and CAD views.*

## Why I built it

I've always enjoyed listening to music, and I wanted to build a portable player that I would actually use. My goal was to be able to listen to high-bit-depth, lossless audio files with a simple, responsive interface and clean audio output.

I initially wanted to support both wired headphones and high-quality Bluetooth audio. However, the ESP32-S3 doesn't support Bluetooth Classic or A2DP, so I decided to focus on getting the best wired audio experience I could with V1.

I started with individual breakout boards to test the different components before designing a custom PCB in KiCad. I wanted to bring the audio circuitry, power management, storage, display and controls together on one board and write the firmware to run it.

## How it works

The ESP32-S3 reads FLAC files from the microSD card, decodes them into PCM samples and sends the audio over I2S to the external DAC. The analog signal then goes through a dedicated headphone amplifier to the 3.5 mm jack.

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

The MAX17048 is included in the hardware design, although I haven't implemented battery monitoring in this version of the firmware.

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

### PCB design and audio noise

One of my biggest concerns when designing the PCB was keeping noise out of the audio circuitry. With a switching regulator, digital interfaces and sensitive analog components all on the same board, I wanted to be careful about both the placement of components and how I routed power.

I kept the DAC and headphone amplifier away from the buck-boost converter and its inductor. I also used separate ferrite-bead filters on the audio and microSD power supplies (600 Ω and 220 Ω nominal impedance, respectively), along with decoupling capacitors close to the ICs.

The PCB is 50 × 110 mm and 1.6 mm thick. I used four layers so I could have a dedicated ground plane and power layer while routing most signals on the top and bottom layers. I paid particular attention to return paths, the switching regulator layout and antenna clearance.

I added an MCP23008 I2C GPIO expander to give myself more I/O for the controls without using up as many pins on the ESP32-S3.

For more details, see my [hardware design notes](docs/hardware.md).

## Firmware

I wrote the firmware in C and C++ using ESP-IDF. My main focus was getting audio playback and the user interface to work together without interrupting the music.

When the player starts up, it mounts the microSD card using a 4-bit SDMMC interface and scans its directories for FLAC files. I used the microFLAC decoder to convert the files into PCM samples, which are sent to the DAC over a 32-bit I2S interface. The I2S sample rate is adjusted to match the audio file, and volume is controlled digitally before the samples are sent to the DAC.

Playback runs in a separate FreeRTOS task so the ESP32-S3 can continue handling the display and physical controls. I built a simple user interface using a custom framebuffer for the 240 × 320 ST7789 display. The buttons and ANO rotary encoder are used to browse the music library, select tracks and adjust volume.

Memory management was a big part of getting playback working properly. I used the ESP32-S3's PSRAM for larger buffers while keeping DMA-capable buffers in internal RAM. I also added mute and amplifier enable sequencing, a test-tone generator and USB serial diagnostics to help with testing the audio circuitry.

See the [firmware folder](firmware/) for the source code and build instructions.

## Building and debugging V1

I had the PCB manufactured, hand-soldered the components and programmed the ESP32-S3. I was able to get a fully functional player with audio playback, a display and physical controls.

One of the more interesting problems I ran into was noise during playback. Because I had put so much effort into the PCB layout and power filtering, I was concerned that I had made a mistake in the hardware design. I started investigating it with my oscilloscope, but eventually found that the problem was actually in my firmware. I had not been allocating PSRAM correctly.

After fixing the memory allocation, the noise I was hearing was gone. It was a good example of why it's important to look at both the hardware and software when debugging an embedded system, especially when the problem shows up in the analog output.

I haven't measured the noise floor, THD+N or dynamic range with dedicated audio test equipment, so I can't put numbers on the audio performance yet.

## What I'm changing in V2

V1 worked, but there were a few things I wasn't happy with. I had the display connector oriented incorrectly for the way I wanted to mount the screen, the buttons weren't ideal for the enclosure, and I ran into some issues with my hand-soldered components.

I'm using what I learned from V1 to make a smaller, more practical player. Some of the things I'm working on are:

- A more compact PCB, corrected display connector and better controls.
- More test points, clearer silkscreen and easier access for programming and debugging.
- Physical power isolation and hardware audio muting.
- An ES9219Q DAC with an integrated headphone amplifier and a dedicated low-noise power supply.
- More storage options and better wireless connectivity, depending on what Bluetooth audio hardware I end up using.

V2 is still in development. The [V2 plans](docs/v2-roadmap.md) go into more detail about the changes I'm considering.

## Project files

| Location | What's in it |
| --- | --- |
| [Firmware](firmware/) | ESP-IDF project, application code and local FLAC decoder |
| [KiCad project](hardware/kicad/) | Original schematic and PCB files |
| [Schematic PDF](hardware/schematics/SCHEMATICS.pdf) | Full schematic |
| [BOM](hardware/bom/full-bom.csv) | Component list |
| [Manufacturing files](hardware/manufacturing/) | Archived Gerbers, drill files and assembly exports |
| [Design gallery](media/) | PCB renders, routing layers and CAD views |
| [Hardware notes](docs/hardware.md) | Component choices, power and PCB layout |
| [Debugging notes](docs/bring-up.md) | What went wrong during testing and how I fixed it |
| [V2 plans](docs/v2-roadmap.md) | Changes I'm working on for the next revision |

The source files can be browsed directly here. I've also kept the [V1 ZIP archive](ESP32S3_V1_Complete_GitHub_upload.zip) for anyone who wants to download the original package. See the firmware and hardware READMEs for build and library requirements.

