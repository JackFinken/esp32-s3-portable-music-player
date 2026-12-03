# V2 roadmap

**Status: planned / in development.** None of the following changes are represented as demonstrated V1 features.

V2 aims to retain the successful wired playback architecture while improving size, mechanical integration, audio circuitry, serviceability and usability.

| Area | Planned change |
| --- | --- |
| Audio | ES9219Q integrated DAC/headphone amplifier; dedicated low-noise supply |
| Power | Retain charger and buck-boost approach; investigate separate audio and digital rails, hardware mute and physical power isolation |
| Mechanical | Smaller PCB, corrected display connector orientation, improved buttons |
| Debugging | More accessible test points, improved silkscreen, reliable EN/reset and programming access |
| Storage | Evaluate greater storage capacity and flexibility |
| Firmware | Improve interface responsiveness and evaluate software DSP (EQ, crossfeed, loudness) |
| Wireless | Evaluate external antenna and compatible audio transport or separate Bluetooth subsystem |

The ESP32-S3 does not implement Bluetooth Classic A2DP. Antenna changes alone do not add support for conventional Bluetooth headphone audio. Wireless audio compatibility remains an architectural decision.

Proposed power architecture: BQ24075 power path → TPS63070 buck-boost at a planned 3.6 V → separate regulated supplies for audio and processing. Final voltages, sequencing, current capability and ES9219Q support circuitry require schematic and datasheet verification.

Success criteria include reliable bring-up, corrected mechanical fit, repeatable playback, improved serviceability and measured audio performance. No V2 performance improvement is claimed until tested.
