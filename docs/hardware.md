# V1 hardware architecture

The as-built prototype integrates power management, digital processing and audio output on a 50 × 110 mm, 1.6 mm four-layer PCB.

## Audio signal chain

The ESP32-S3 transfers decoded PCM samples over I2S to the PCM5102A stereo DAC. Its analog outputs feed a TPA6132A2 headphone amplifier and a 3.5 mm jack. The dedicated amplifier separates the headphone-driving requirement from the DAC.

## Power

USB-C supplies the BQ24075 single-cell charger and power-path controller. The TPS63070 buck-boost generates the system's 3.3 V rail as the battery voltage changes. The MAX17048 monitors battery state of charge. The prototype uses a nominal 3.7 V, 3000 mAh battery.

L2 (600 Ω nominal impedance) filters the AUDIO_3V3 branch, and L3 (220 Ω nominal impedance) filters the SD_3V3 branch. Local decoupling complements the filters. Component placement separates the audio circuitry from the switching power section.

## Digital interfaces

- I2S: DAC audio data and clocks.
- SPI: TFT display.
- SD interface: removable microSD music storage.
- I2C: MAX17048 fuel gauge and MCP23008T-E/SS GPIO expansion. The published firmware snapshot does not implement MAX17048 monitoring.
- Physical buttons and rotary encoder: navigation and playback control.
- USB: firmware programming and debugging.

## PCB stackup

| Layer | Purpose |
| --- | --- |
| L1 | Primary signal routing and component placement |
| L2 | Ground reference |
| L3 | Power distribution |
| L4 | Additional signal routing |

The layout prioritizes physical separation between noise-sensitive analog circuits and the buck-boost converter, short supply decoupling paths, and a dedicated ground reference.

## Source status

The supplied KiCad 10.0 project contains the root schematic and all six referenced sheets, the PCB, BOM and archived fabrication outputs. The PCB outline confirms 50 × 110 mm and nominal thickness 1.6 mm. The BOM confirms ESP32-S3-WROOM-1-N16R8, MCP23008T-E/SS and Molex 5025700893. The external EasyEDA2KiCad libraries and 3D models are not included; the used symbols and placed footprints are embedded in the schematic and board. Source files and renders are prepared for upload. The archived August 21 DRC report is not a fresh check of the final board: the later report lists 231 warnings, zero errors and zero unconnected pads. Re-run ERC/DRC and verify fabrication files before manufacturing.
