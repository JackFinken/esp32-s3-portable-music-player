# V1 hardware design

I designed the player in KiCad around a 50 × 110 mm, 1.6 mm thick four-layer PCB. My main goal was to fit everything onto one board while keeping the audio circuitry as far away from the switching power circuitry as possible.

## Audio

I used a PCM5102A stereo DAC connected to the ESP32-S3 over I2S and a TPA6132A2 headphone amplifier to drive the 3.5 mm jack. Having a separate headphone amplifier meant I didn't have to rely on the DAC to drive headphones directly.

## Power

The player uses a nominal 3.7 V, 3000 mAh battery. I chose the BQ24075 to handle charging and power-path management over USB-C. The TPS63070 buck-boost converter provides a regulated 3.3 V supply as the battery voltage changes.

I added a MAX17048 fuel gauge for battery monitoring, although I haven't implemented communication with it in the V1 firmware.

I used two ferrite beads to filter separate power branches:

- L2: 600 Ω nominal impedance on AUDIO_3V3.
- L3: 220 Ω nominal impedance on SD_3V3.

I also used local decoupling and kept the DAC and amplifier away from the buck-boost converter and inductor.

## Interfaces and controls

| Interface | What I used it for |
| --- | --- |
| I2S | Audio data and clocks for the DAC |
| SPI | TFT display |
| 4-bit SDMMC | microSD music storage |
| I2C | MCP23008T-E/SS GPIO expander and MAX17048 fuel gauge |
| Buttons and rotary encoder | Navigation and playback control |
| USB | Programming and debugging |

I included a GPIO expander because I wanted more flexibility with the controls without dedicating as many ESP32-S3 pins to them.

## PCB layers

| Layer | Purpose |
| --- | --- |
| L1 | Main signal routing and component placement |
| L2 | Ground plane |
| L3 | Power distribution |
| L4 | Additional signal routing |

Using four layers gave me a dedicated ground reference and more room to route the signals. I tried to keep return paths and decoupling connections short and avoid routing sensitive audio circuitry near the switching converter.

## KiCad files

The [V1 archive](../ESP32S3_V1_Complete_GitHub_upload.zip) includes the KiCad 10.0 project, root schematic and six referenced sheets, PCB, BOM and fabrication files. The BOM identifies the ESP32-S3-WROOM-1-N16R8, MCP23008T-E/SS and Molex 5025700893 microSD connector.

Some of the original EasyEDA2KiCad libraries and 3D models aren't included. The symbols and footprints used on the board are embedded in the project, but the external libraries may need to be restored for editing or rendering.

The later saved DRC report shows 0 errors, 0 unconnected pads and 231 warnings. That is a historical report, not a new check of the final PCB. If you're using these files to manufacture a board, rerun ERC and DRC and check the fabrication outputs first.
