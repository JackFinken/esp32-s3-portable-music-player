# Prototype bring-up and debugging

## Outcome

The first revision was fabricated, assembled and successfully operated as a functional portable music player. This is an engineering prototype, not a production-qualified device.

## Audible noise investigation

During initial playback, audible noise prompted oscilloscope-based investigation of the hardware. The underlying issue was ultimately traced to incorrect PSRAM allocation in the firmware. Correcting the allocation eliminated the observed noise.

The important distinction is that the symptom appeared at the analog output, but its source was in the digital firmware. It reinforced the importance of considering memory management and the complete playback pipeline when investigating audio artifacts.

## Mechanical and assembly lessons

- Display connector orientation did not match the intended physical arrangement.
- Button selection and placement need improvement.
- Hand-soldered components presented assembly issues.

These observations motivate a new revision despite the successful initial operation.

## Verification limits

Functional operation and noise resolution are based on prototype testing. No instrumented THD+N, dynamic range, noise floor, battery endurance or maximum verified sample rate is published here.

For future validation, record test conditions, supply voltages, headphone load, audio format, oscilloscope captures and firmware revision. Preserve representative playback and interface demonstrations.
