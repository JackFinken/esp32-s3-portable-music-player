# V1 hardware architecture

The as-built prototype integrates power management, digital processing and audio output on a 50 × 110 mm four-layer PCB.

## Audio signal chain

The ESP32-S3 transfers decoded PCM samples over I2S to the PCM5102A stereo DAC. Its analog outputs feed a TPA6132A2 headphone amplifier and a 3.5 mm jack. The dedicated amplifier separates the headphone-driving requirement from the DAC.

## Power

USB-C supplies the BQ24075 single-cell charger and power-path controller. The TPS63070 buck-boost generates the system's 3.3 V rail as the battery voltage changes. The MAX17048 monitors battery state of charge. The prototype uses a nominal 3.7 V, 3000 mAh battery.

Ferrite beads filter the audio and microSD supply branches. Local decoupling complements the filters. Component placement separates the audio circuitry from the switching power section.

## Digital interfaces

- I2S: DAC audio data and clocks.
- SPI: TFT display.
- SD interface: removable microSD music storage.
- I2C: fuel gauge and GPIO expansion.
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

The final schematic and PCB files are not yet published. Exact component variants, pin assignments, ferrite values, connector orientation and manufacturing outputs should be checked against the final KiCad project before reproducing the board.
