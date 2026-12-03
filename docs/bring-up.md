# Building and debugging V1

I started by testing the individual components on breakout boards before moving to my own PCB. Having already worked with the display, storage and audio components helped, but getting everything working together on the custom board brought up some new problems.

## Power and programming

During initial bring-up I discovered that the battery connector polarity was reversed. Correcting the wiring allowed me to continue testing the board. I checked the power rails with a multimeter and later measured a stable 3.3 V at the ESP32-S3.

I also had intermittent USB/JTAG enumeration and programming problems. A stable supply helped narrow down the troubleshooting, but it didn't explain every issue I was seeing. I eventually got the ESP32-S3 programmed and running the player firmware. I don't want to carry the same programming difficulties into V2, so I'm planning to revisit the EN/reset circuitry and make the test points and USB connections easier to access.

## FLAC playback

At first, FLAC files would fail to play. The serial logs helped me narrow down one of the problems:

| Memory reported by the firmware | Size |
| --- | ---: |
| Requested decoder output buffer | 36,864 bytes |
| Total free heap | 47,120 bytes |
| Largest available free block | 31,744 bytes |

Although there was enough free memory in total, there wasn't a large enough block for the decoder's request. I changed the memory configuration to make use of the ESP32-S3's external PSRAM. The FLAC bridge allocates its input and decoded-output buffers in PSRAM, and the local copy of microFLAC uses configurable memory allocation with a preference for PSRAM. The firmware also uses internal RAM for buffers that need DMA-capable memory.

See [flac_bridge.cpp](../firmware/main/flac_bridge.cpp) and [alloc.h](../firmware/components/micro-flac/src/alloc.h) for the relevant code.

## Audio noise

After getting FLAC playback working, I noticed some static in the headphone output. I initially suspected the hardware because I had spent so much time separating the audio circuitry from the switching regulator and filtering the power supplies.

I used an oscilloscope to investigate the audio path and continued debugging the software. After correcting the PSRAM allocation, the audible noise was gone. This taught me a lot about how closely firmware and hardware can affect each other in an embedded audio system.

I still want to improve the grounding and power distribution in V2 and add hardware muting. I haven't done formal measurements of THD+N, dynamic range, noise floor or battery life, so I don't have quantitative results to compare yet.

## Mechanical design and hand-soldering

The J3 display connector was oriented incorrectly for my intended mounting arrangement, and the part I ordered didn't fit as intended. I also wasn't happy with my button choices for the enclosure.

During hand-soldering and rework, I lifted a PCB pad. That made repairing the board more difficult and showed me why I need to think about assembly and rework when designing the layout, not just whether the traces fit.

For V2 I want to check the connector orientation and mechanical fit before ordering the board, improve the controls, leave better access to components and test points, and use a stencil for smaller ICs where appropriate.

## What I want to improve in V2

The first board worked, but I want the next board to be easier to assemble, test and use. Some of the changes are fixes for mistakes I made on V1, while others are improvements I want to make to the audio circuitry, storage and wireless capabilities.

See my [V2 plans](v2-roadmap.md) for the design changes I'm working on. These are still plans rather than fixes I've tested on a second board.
