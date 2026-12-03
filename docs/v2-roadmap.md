# Plans for V2

I got V1 working before damaging some of the pads during rework. For V2, I want to fix the things I wasn't happy with and improve the audio circuitry, controls, mechanical design and overall size. I'm still working on the new schematic, so these are plans rather than features I've built and tested.

| Area | What I want to improve |
| --- | --- |
| Audio | Move to the ES9219Q DAC with an integrated headphone amplifier and a dedicated low-noise supply |
| Power | Keep the charger and buck-boost approach, investigate separate audio and digital supplies, add hardware mute and physical power isolation |
| Mechanical | Make the board smaller, fix the display connector orientation and improve the buttons |
| Debugging | Add more test points, improve silkscreen and fix EN/reset and programming access |
| Storage | Look into higher capacity and more flexible storage options |
| Firmware | Improve UI responsiveness and experiment with software EQ, crossfeed and loudness |
| Wireless | Investigate an external antenna and a compatible Bluetooth audio solution |

## Audio and power

I'm currently planning to keep the BQ24075 charger and TPS63070 buck-boost converter, but run the converter at around 3.6 V and use separate regulated supplies for the audio circuitry and ESP32-S3. I still need to verify the supply voltages, current requirements, power sequencing and the ES9219Q support circuitry before finalizing the schematic.

## Bluetooth

I'd still like to support high-quality wireless headphones. The ESP32-S3 doesn't support Bluetooth Classic A2DP, and changing the antenna won't fix that limitation. I'm considering an external antenna for wireless connectivity and looking into whether a separate Bluetooth audio solution makes sense.

## Testing

I'd like V2 to be easier to assemble and debug, fit together properly in the enclosure and have more consistent playback. I also want to measure the audio performance rather than just rely on how it sounds.
