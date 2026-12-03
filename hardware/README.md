# V1 hardware

This is the custom PCB I designed in KiCad 10.0 after testing the individual components on breakout boards. Some of my manufacturing files use the name MP3VER3.0Final, which was an internal design revision name, not the V2 project I'm working on now.

## Design files

- [KiCad project](kicad/): open `mp3 fin.kicad_pro`. The root schematic and all six hierarchical sheets are included.
- [Schematic PDF](schematics/SCHEMATICS.pdf): a PDF export of the schematic.
- [Full BOM](bom/full-bom.csv): component list from the schematic.
- [Manufacturing files](manufacturing/): original Gerber/drill ZIP, assembly BOM, placement files and netlist.
- [Saved DRC reports](validation/): the later report lists 0 errors, 0 unconnected pads and 231 warnings.
- [PCB and CAD renders](../media/): views of my design and routing.

For more detail on the component choices, ferrite filters and four-layer stackup, see my [hardware design notes](../docs/hardware.md).

## Library requirements

I used EasyEDA2KiCad for some of the symbols, footprints and 3D models. The original external libraries aren't included here, but the used symbols and placed footprints are embedded in the schematic and PCB. You may need to restore the external libraries and configure EASYEDA2KICAD if you want to update components or reproduce the 3D views. The project-local Display.pretty directory was empty in my archive.

The manufacturing exports and DRC reports are saved files from development, not new exports or checks of the final board. Rerun ERC and DRC and check the fabrication files before ordering boards.
