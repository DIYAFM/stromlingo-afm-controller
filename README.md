# Strømlingo DIY AFM controller

The [Strømlingo DIY AFM](https://www.stromlinet-nano.com/open-source) is a nanometre-resolution atomic force microscope built on an open framework by Stromlinet Nano. Its Arduino-based controller code is open source and supplied with every purchase; the instrument itself is not fully open source. Read the full explanation on the [open-source page](https://www.stromlinet-nano.com/open-source).

## What this repository covers

This repository documents the open-source Arduino-based controller of the Strømlingo DIY AFM. The controller drives the scan, reads the cantilever signal and passes the data back to a laptop or desktop computer over a single USB connection. There is no proprietary interface card and no dedicated workstation to buy.

Teaching and research groups can read the controller code, change it and write their own measurement procedures rather than treating the controller as a closed box.

## Repository contents

- `arduino/Streamlined_AFM_Controller_v4.ino`: firmware for the Python control software.
- `arduino/2025_Arduino_Firmware_for_HTML_Control.ino`: firmware for the HTML control interface (2025).
- `arduino/legacy-java/`: earlier firmware for the Java control software.
- `labview/`: educational LabVIEW example, with the VI and its project file.
- `LICENSE`: Creative Commons Attribution 4.0 International (CC BY 4.0).

## The instrument at a glance

- Nanometre-resolution atomic force microscope based on CD/DVD optical pickup units (Blu-ray coming soon).
- Base instrument: 1.8 Hz scan rate, 256 x 256 pixels, XY scan range of approximately 25 / 12.5 µm, Z resolution of approximately 0.5 / 1.5 nm.
- Ships pre-assembled, with manuals and calibration videos included.
- Priced under €5,000 (€2,999) for the base instrument, excluding VAT and shipping.
- Bought by 29 institutions on 6 continents and used in 72 published papers.
- The technology originates from the national metrology institute of Germany.

## What is open and what is not

The open-source part is the Arduino-based controller code, which is supplied with every purchase. The Strømlingo DIY AFM as a whole is sold as an assembled open framework and is not an open-source instrument.

## Separate high-speed research upgrade

A high-speed controller upgrade was published by a university research team in HardwareX (volume 12, 2022): [doi.org/10.1016/j.ohx.2022.e00341](https://doi.org/10.1016/j.ohx.2022.e00341). It builds on the Strømlingo DIY AFM by adding an external FPGA board with its own openly published control software. It is a separate research design, is not sold by Stromlinet Nano and is not included in the base price.

## Links

- [Open source](https://www.stromlinet-nano.com/open-source)
- [Technology](https://www.stromlinet-nano.com/technology)
- [Instrument specification](https://www.stromlinet-nano.com/instrument)
- [AFM for teaching](https://www.stromlinet-nano.com/teaching)
- [Request a quote](https://www.stromlinet-nano.com/quote)

## License

Copyright (c) 2026 Stromlinet Nano. The files in this repository are licensed under Creative Commons Attribution 4.0 International (CC BY 4.0). See `LICENSE` for the full text.

## Contact

Stromlinet Nano, service@stromlinet-nano.com, [www.stromlinet-nano.com](https://www.stromlinet-nano.com/)
