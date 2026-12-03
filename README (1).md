# V1 Hardware

Final supplied KiCad design archive: `mp3 fin` (fabrication exports named `MP3VER3.0Final`). This naming is a historical internal revision label, not the next-generation V2 project.

- [KiCad project](kicad/): open `mp3 fin.kicad_pro` in KiCad 10.0. Root schematic and all six referenced sheets are present.
- [Schematic PDF](schematics/SCHEMATICS.pdf): exported design reference.
- [Full BOM](bom/full-bom.csv): original schematic BOM; verify hand-installed components against the board.
- [Manufacturing exports](manufacturing/): original Gerber/drill ZIP, assembly BOM, positions, designators and IPC netlist. These are archived exports, not newly generated or verified against the final source.
- [Historical DRC reports](validation/): August 21, 2026, for a board named MP3VER3.0.kicad_pcb. The later report lists 231 warnings, zero errors and zero unconnected pads. This is not a fresh DRC of the supplied board; rerun ERC and DRC before ordering.
- [PCB and CAD renders](../media/): original design screenshots and layer views, not photos of an assembled physical prototype.

## Design summary

50 × 110 mm, 1.6 mm nominal thickness, four copper layers: top signal, ground, power, bottom signal. Main components include ESP32-S3-WROOM-1-N16R8, PCM5102APWR, TPA6132A2RTER, BQ24075RGTR, TPS63070RNMR, MAX17048G+T10, MCP23008T-E/SS, Molex 5025700893 microSD connector, SJ2-35954A-SMT-TR headphone jack and USB ESD protection TPD4E05U06DQAR. Audio rail L2 and storage rail L3 are ferrite filtered (nominal impedance values 600 and 220 ohms respectively, not inductances).

## Library requirements

The schematic files embed their used symbols and the PCB embeds placed footprints. However, the source archive does not include the external EasyEDA2KiCad symbol/footprint library or its 3D models. The original project-local `Display.pretty` directory was empty. To update symbols/footprints or reproduce full 3D rendering, install the original libraries and configure `EASYEDA2KICAD`; use the standard KiCad 10 libraries as well. Missing models may affect 3D rendering but do not remove the copper layout. No library reconstruction or edits to the original board geometry were made.

The original project and schematic/PCB files are retained byte-for-byte. KiCad was not available in the packaging environment, so opening, ERC/DRC and manufacturing verification have not been performed here.
