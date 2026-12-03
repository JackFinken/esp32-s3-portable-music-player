# V1 firmware

This is the version of the firmware I was using when I got FLAC playback working on my custom PCB on September 23, 2026. The splash screen reads `FULL PLAYER V10 32BIT`. I wanted to keep the code that actually worked rather than refactor it just for GitHub.

## What's implemented

- FLAC playback from a microSD card over 4-bit SDMMC, with a library of up to 128 tracks.
- microFLAC decoding, 32-bit PCM over I2S, sample-rate switching, software volume and DAC/amplifier muting.
- A custom RGB565 framebuffer for the ST7789 240 × 320 display, physical buttons and an ANO rotary encoder on a Seesaw I2C interface.
- FreeRTOS playback tasks, explicit PSRAM/internal RAM allocation, USB serial diagnostics and a test-tone generator.

I haven't added MP3 or WAV decoding or MAX17048 battery monitoring to this version.

## Building the firmware

I used ESP-IDF 5.5.3 with the ESP32-S3. The original `sdkconfig` is included and specifies 16 MB flash, a 160 MHz CPU and octal PSRAM at 80 MHz.

Open an ESP-IDF 5.5.3 terminal in this folder:

```sh
idf.py build
idf.py -p PORT flash monitor
```

Replace `PORT` with the actual serial port. Check the pin assignments in [main/untitled1.c](main/untitled1.c) against your hardware before flashing.

## FLAC decoder and memory allocation

I used [microFLAC 0.2.0](https://github.com/esphome-libs/micro-flac). My local copy has changes to `src/alloc.h`, so I've included it in [components/micro-flac](components/micro-flac/) instead of relying on a fresh download of the library. The original manifest and dependency lock are in [provenance](provenance/). The application code and SDK configuration are unchanged; the manifest points to the local library.

The decoder and its bundled micro-ogg-demuxer retain their original license files. I haven't selected a license for my own project yet.

I tested the original firmware on my board, but the reorganized project hasn't been compiled or flashed again since it was packaged.
