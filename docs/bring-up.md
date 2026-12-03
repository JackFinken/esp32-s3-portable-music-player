# Assembly and debugging

After testing the individual components on breakout boards, I had my custom PCB manufactured and assembled the first prototype by hand. I started with the power circuitry, then worked on programming the ESP32-S3 and getting the peripherals working one section at a time.

## Power and programming

USB programming was one of the first things I struggled with. I checked the power rails and revisited the USB connections and EN/BOOT setup before I was able to move on to testing the rest of the board.

Working on the physical PCB made me realize how much easier troubleshooting would have been with more test points and clearer silkscreen labels. For V2, I want to improve those and revisit the reset and programming circuitry.

## FLAC playback and memory allocation

Getting FLAC files to decode reliably took some work. The decoder needs large buffers, and the ESP32-S3 has both internal RAM and external PSRAM. I had to be deliberate about which buffers went where rather than relying on the default memory allocation.

The FLAC bridge allocates its input and decoded output buffers in PSRAM, and the local copy of microFLAC has configurable memory allocation. The firmware also uses internal RAM for DMA-capable buffers.

The relevant code is in [flac_bridge.cpp](../firmware/main/flac_bridge.cpp) and [alloc.h](../firmware/components/micro-flac/src/alloc.h).

## Debugging the audio noise

I noticed audible noise at the headphone output during testing. Since noise had been one of my biggest concerns when designing the board, I initially suspected the power supply or audio circuitry and used my oscilloscope to investigate.

Eventually, I tracked the noise down to a mistake I'd made with PSRAM allocation in the firmware. Once I corrected that, the noise disappeared.

This was one of the more interesting problems I ran into because the issue was showing up at the analog output, but the cause was in the software.

## Mechanical design and rework

I had the display connector oriented incorrectly for the way I wanted to mount the display. I also wasn't happy with the buttons I had chosen. For V2, I want to check the orientation of the connectors and the mechanical fit of the display and controls before ordering the board.

After getting the full player working, I damaged a few pads during hand-soldering and rework. Some lifted or were destroyed, and the original physical prototype is no longer fully functional. It was frustrating, but it happened after I had already tested the complete playback system.

I'm planning to make V2 easier to assemble and rework, add more test points and use a stencil where appropriate for the smaller components.

## Results

V1 was a fully functional music player before the rework damage. I could play music from the microSD card through wired headphones and use the display and physical controls. I haven't done formal measurements of distortion, headphone output power, noise floor or battery runtime yet.

I'm using what I learned from building and debugging this board to improve the next revision. See my [V2 plans](v2-roadmap.md) for what I'm working on now.
