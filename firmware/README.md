# V1 firmware

The firmware is included in the [V1 project archive](../ESP32S3_V1_Complete_GitHub_upload.zip). Extract it and open the `firmware` folder in your ESP-IDF environment.

This is based on my working FLAC playback project from September 23, 2026, using ESP-IDF 5.5.3. I've kept the original application code and configuration rather than refactoring the version that worked on my board.

The archive also includes the local microFLAC 0.2.0 library because my copy has changes to its memory allocation code. The original dependency information is preserved in the archive.

The reorganized project hasn't been rebuilt and flashed since it was packaged. I'd recommend using ESP-IDF 5.5.3 and checking the build before making any changes to the configuration.

The firmware currently supports FLAC playback, not MP3 or WAV, and does not yet implement MAX17048 battery monitoring.
