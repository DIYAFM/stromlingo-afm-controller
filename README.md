<p align="center">
  <a href="https://www.stromlinet-nano.com/"><img src="assets/stromlinet-nano-logo.png" alt="Stromlinet Nano" width="420"></a>
</p>

# Strømlingo DIY AFM controller

The [Strømlingo DIY AFM](https://www.stromlinet-nano.com/open-source) is a nanometre-resolution atomic force microscope built on an open framework by Stromlinet Nano. Its Arduino-based controller code is open source and supplied with every purchase; the instrument itself is not fully open source. Read the full explanation on the [open-source page](https://www.stromlinet-nano.com/open-source).

## What this repository covers

This repository documents the open-source Arduino-based controller of the Strømlingo DIY AFM. The controller drives the scan, reads the cantilever signal and passes the data back to a laptop or desktop computer over a single USB connection. There is no proprietary interface card and no dedicated workstation to buy.

Teaching and research groups can read the controller code, change it and write their own measurement procedures rather than treating the controller as a closed box.

## Repository contents

- `arduino/2025_Arduino_Firmware_for_HTML_Control.ino`: firmware for the HTML control interface (2025).
- `arduino/legacy-java/`: earlier firmware for the Java control software.
- `labview/`: educational LabVIEW example, with the VI and its project file.
- `arduino/fastscan/`: Strømlingo FastSine firmware v1.3 for high-speed sinusoidal scanning, with precompiled Arduino Nano hex files.
- `html-control/`: Strømlingo FastSine browser control software for the FastSine firmware (2027.1.1, and 2027.1 kept for reference).
- `LICENSE`: Creative Commons Attribution 4.0 International (CC BY 4.0).

## Strømlingo FastSine 2027.1.1: fast-scan Chrome control software

Strømlingo FastSine 2027.1.1 is the browser control software for the Strømlingo DIY AFM with the classic Arduino Nano controller. It runs locally in desktop Google Chrome or Microsoft Edge on Windows, macOS and Linux through the Web Serial API. No installation is required. Firefox and Safari do not support Web Serial.

Together with the Strømlingo FastSine firmware v1.3, it replaces the 9600-baud text communication of the earlier HTML-control firmware with a 1,000,000-baud binary protocol. The firmware drives the X axis with a continuous sinusoidal waveform and samples the focus error signal at uniform time intervals over the full sine period. The control software then finds the turnaround phase lag and cuts aligned trace, retrace and difference images. It also provides a live focus error signal plot with a guided Focus and Stabilizer Assistant, DVD track calibration, optional retrace capture, and export to CSV, PNG and Gwyddion .gsf.

Recommended scan settings stated in the accompanying documentation: up to 15 Hz line rate at 256 x 256 pixels and up to 20 Hz at 128 x 128 pixels.

### Files

- `html-control/Stromlingo_FastSine_2027.1.1.html`: single-file control software, Strømlingo FastSine 2027.1.1 (current).
- `html-control/Stromlingo_FastSine_2027.1.html`: previous release, Strømlingo FastSine 2027.1.
- `arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino`: FastSine firmware v1.3 source for the Arduino Nano (ATmega328P).
- `arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_newboot.hex`: compiled for the Nano with the new bootloader (upload at 115200 baud).
- `arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_oldboot.hex`: compiled for the Nano with the old bootloader (upload at 57600 baud).

### Flash the firmware

1. Connect the Arduino Nano to the computer with a USB cable.
2. Either open `arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino` in the Arduino IDE, select **Tools > Board > Arduino Nano**, choose the processor (ATmega328P, or ATmega328P (Old Bootloader) if uploading fails), select the serial port and click **Upload**.
3. or upload a precompiled hex file with the Arduino IDE or avrdude, using the file that matches the bootloader of your Nano.
4. Flashing is needed only once. Close the Arduino IDE Serial Monitor before opening the control software, because only one program can use the serial port at a time.

### Run the control software

1. Download `html-control/Stromlingo_FastSine_2027.1.1.html` and open it in desktop Chrome or Edge.
2. Keep the baud rate selector at **1,000,000 baud**.
3. Click **Connect USB** and select the Arduino Nano serial port.
4. After the Nano resets, the status badge shows the connection and the firmware badge shows **FW: Stromlingo_FastSine 2027.1** (or **FW: v1.3** with earlier firmware that does not answer the version query). The live focus error signal starts automatically.
5. Use the Focus and Stabilizer Assistant to align the focus, then set the resolution and line rate in **Scan Control** and click **Start Scan**.
6. Without hardware, click **Simulator** to try the interface offline.

### What's new in 2027.1.1

- Interface restyled in company colours
- Phase workflow aligned with the current full-period phase-cut release of the original control software. A comparison showed that the phase and scan code of 2027.1 was already identical to that release, so the phase functions, controls and defaults are unchanged: scan in "v1.3 Full-Period Sine" mode, then **Estimate Phase (Cross-Corr)** (also run automatically when the scan finishes), optionally **Refine φ with DVD straightness**, check the aligned trace and retrace images, and optionally **Apply residual DVD LUT on top**. φ is stored separately for each line rate. See [PHASE_WORKFLOW.md](PHASE_WORKFLOW.md).
- PNG and CSV export metadata now also record the phase lag φ (µs, degrees and samples), how it was obtained (cross-correlation or DVD-refined), the line rate it belongs to, whether the residual DVD LUT was applied, the trace/retrace correlation, and the stored φ for each line rate.
- Version strings in the page show 2027.1.1. The firmware is unchanged: the version query `Q` still returns `Stromlingo_FastSine 2027.1`.

### What's new in 2027.1

- Startup splash screen with the Strømlinet Nano logo, the name Strømlingo FastSine 2027.1 and the website address. It fades out after about 1.5 seconds or when clicked. The logo also appears in the header.
- Firmware version query: after the ID handshake, the control software sends `Q`. Firmware that supports the query answers with packet type 0x0A containing the version string `Stromlingo_FastSine 2027.1`, which is shown in the firmware badge. The ID handshake itself is unchanged (packet type 0x01, name `Stromlingo_FastSine`, version 1.3), so earlier firmware still connects and simply keeps showing `FW: v1.3`.
- Automatic disconnect detection for USB unplug, read or write errors, and a port closed by the device. A banner with a `Reconnect` button appears, and a scan in progress is stopped.
- Scan parameter checks: Nx (4 to 256, multiple of 4), Ny (1 to 256), line rate (firmware range 0.2 to 500 Hz) and turnaround crop (0 to 20 %). Invalid values are marked and block `Start Scan`. A line rate above the estimated ADC or UART ceiling shows a warning.
- PNG and CSV exports include the scan parameters, export date, software version and firmware version: a header block of `#` lines in the CSV, and tEXt chunks in the PNG.
- `Export Settings` and `Import Settings` save and restore the stored calibration, linearization and phase settings (the `stromlingo_ctrl_*` entries) as a JSON file.

## AI agent ready

This repository provides agent context, a documented serial protocol and a JSON tool schema in [ai-agent/](ai-agent/).
Users can use these files to let their own AI agent drive the instrument through Web Serial or a serial library.
See also [AGENTS.md](AGENTS.md) for an overview of the documentation and the safety requirements.
This material is provided as documentation; users must supervise the instrument at all times.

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

## Legacy (old versions, not maintained)

Strømlingo FastSine 2027.1.1 is the current control software, used with the Strømlingo FastSine firmware v1.3.

- `arduino/legacy-python/Streamlined_AFM_Controller_v4.ino`: older firmware kept for reference only. It is not maintained.

## License

Copyright (c) 2026 Stromlinet Nano. The files in this repository are licensed under Creative Commons Attribution 4.0 International (CC BY 4.0). See `LICENSE` for the full text.

## Contact

Stromlinet Nano, service@stromlinet-nano.com, [www.stromlinet-nano.com](https://www.stromlinet-nano.com/)
