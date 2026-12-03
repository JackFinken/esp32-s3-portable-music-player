# Building and debugging V1

## Getting the board working

I had the first revision manufactured, hand-soldered the components and programmed it myself. I was able to get a fully working music player with the power circuitry, ESP32-S3, SD card, display, controls and headphone output all working together.

## Tracking down the audio noise

During my initial playback testing, I noticed noise in the headphone output. Since I was working with a switching regulator and sensitive audio circuitry on the same board, I started by using my oscilloscope to investigate the hardware.

Eventually I traced the problem back to the way I was allocating PSRAM in my firmware. Once I corrected the memory allocation, the audible noise went away.

This was probably one of the more useful things I learned from V1. I had spent a lot of time trying to prevent hardware noise, but the problem I was actually hearing came from software.

## Things I'd do differently

- I got the display connector orientation wrong for the intended mounting position.
- I wasn't happy with the buttons or how they would fit into the enclosure.
- I had some issues with components I had hand-soldered.

The board worked, but these are some of the reasons I decided to make a V2 rather than keep refining the original board.

## Further testing

So far, my testing has been focused on getting the player working and eliminating the noise I could hear. I haven't measured THD+N, dynamic range, noise floor, battery life or the maximum supported sample rate.

For V2, I'd like to do more repeatable testing with different headphone loads and audio files, and save scope captures along with the firmware version and test conditions.
