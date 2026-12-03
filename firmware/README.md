# V1 firmware

I wrote the firmware in C and C++ using ESP-IDF 5.5.3. The application handles music storage, FLAC decoding, audio output, the display and physical controls.

## Audio playback

The ESP32-S3 mounts the microSD card using 4-bit SDMMC and scans its directories for music, building a library of up to 128 tracks. When a track is selected, microFLAC decodes it into PCM samples. The firmware adjusts the I2S sample rate to match the file and sends 32-bit PCM samples to the external DAC. Software volume control scales the samples before output, and the DAC mute and headphone amplifier enable signals are sequenced when starting or stopping playback.

## User interface

I used a custom RGB565 framebuffer for the 240 × 320 ST7789 display rather than a full GUI library. The physical buttons and ANO rotary encoder let me browse tracks, control playback and adjust volume. The playback task runs separately from the main loop using FreeRTOS so the player can still respond to inputs while music is playing.

## Memory and debugging

The firmware uses both PSRAM and internal RAM for audio and display buffers. I also added USB serial diagnostics and a test-tone generator to make it easier to test individual parts of the audio path.

This version supports FLAC playback. MP3 and WAV decoding and MAX17048 battery monitoring are not implemented.

## Building the firmware

I used ESP-IDF 5.5.3 with the ESP32-S3. The original `sdkconfig` is included and specifies 16 MB flash, a 160 MHz CPU and octal PSRAM at 80 MHz.

Open an ESP-IDF 5.5.3 terminal in this folder:

```sh
idf.py build
idf.py -p PORT flash monitor
```

Replace `PORT` with the actual serial port. Check the pin assignments in [main/untitled1.c](main/untitled1.c) against your hardware before flashing.

## FLAC decoder and memory allocation

I included my modified copy of microFLAC 0.2.0 in [components/micro-flac](components/micro-flac/) because it contains changes to the memory allocation code in `src/alloc.h`. The project uses this local copy. The original dependency manifest and lock file are in [provenance](provenance/).

The decoder and its bundled micro-ogg-demuxer retain their original license files. I haven't selected a license for my own project yet.

I tested this firmware on my board. I haven't rebuilt it since reorganizing the files for this repository.
