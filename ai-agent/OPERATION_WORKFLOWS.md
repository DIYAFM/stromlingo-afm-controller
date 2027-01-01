# Operation workflows: Strømlingo DIY AFM with Strømlingo FastSine 2027.1.1

Strømlinet Nano · https://www.stromlinet-nano.com/

These procedures follow the *Strømlingo DIY AFM User Manual 2027* (version 2027.1, sections given in brackets) and the behaviour of the control software and firmware.

**[HUMAN]** marks a step that needs a person's hands or a person's confirmation. An AI agent guides; it never performs physical steps and never starts a scan without the person's confirmation.

---

## 1. First-time setup and firmware flashing

1. **[HUMAN]** Read the disclaimer and the safety precautions (manual, pages 2 and 6). Never look directly at the laser beam.
2. **[HUMAN]** Make sure all cables are connected before switching on the power. When connecting the flat cable, the metal contact side faces downward.
3. **[HUMAN]** USB driver (Windows, if needed): if the controller is not recognised, unzip `2025 USB 2 Serial Port Driver.zip.zip` (supplied separately with the instrument and not included in this repository; request it from service@stromlinet-nano.com if unavailable), open `CH341SER` and run `SETUP.EXE`. Connect the controller again and check that its serial port is listed.
4. **[HUMAN]** Install the firmware (needed only once):
   1. Connect the controller to the computer with a USB cable.
   2. Source code: open [`arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino`](../arduino/fastscan/Stromlingo_FastSine_v1.3/Stromlingo_FastSine_v1.3.ino) in the Arduino IDE, select **Tools > Board > Arduino Nano**, choose the processor (ATmega328P, or ATmega328P (Old Bootloader) if uploading fails), select the serial port and click **Upload**.
   3. Or precompiled: upload [`arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_newboot.hex`](../arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_newboot.hex) (new bootloader, 115200 baud) or [`arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_oldboot.hex`](../arduino/fastscan/precompiled/Stromlingo_FastSine_v1.3_nano_oldboot.hex) (old bootloader, 57600 baud). If the upload fails, try the other file.
5. **[HUMAN]** Close the Serial Monitor of the Arduino IDE.
6. **[HUMAN]** Download and open [`html-control/Stromlingo_FastSine_2027.1.1.html`](../html-control/Stromlingo_FastSine_2027.1.1.html) in desktop Google Chrome or Microsoft Edge. The startup screen fades after about 1.5 seconds or when clicked.
7. **[HUMAN]** Connect the controller by USB and switch it on.
8. Keep the baud rate selector at **1,000,000 baud**.
9. **[HUMAN]** Click **Connect USB** and select the serial port of the Arduino Nano.
10. Check the firmware badge: `FW: Stromlingo_FastSine 2027.1`. The live FES starts automatically.
11. Optional: click **Simulator** to practise without hardware (`FW: Stromlingo_Sim 2027.1 (simulator)`).

Direct serial control (optional): close the control software, open the port at 1,000,000 baud 8N1, wait about 1.6 s, send `V\n`, read INFO (0x01), send `Q\n`, read VERSION (0x0A). See `SERIAL_PROTOCOL.md` and `examples/web_serial_example.js`.

---

## 2. Laser scanning mode (without AFM probe) [manual, Section 9]

1. **[HUMAN]** Place the sample. In the Focus & Stabilizer Assistant select **Laser Scanning Mode (Sample)**.
2. **[HUMAN]** Set the stabilizer to OFF, DIP SW6 up (1× gain) and SW2 up (slow drift). Connect USB.
3. **[HUMAN]** Click **Start Sweep Capture** and turn the precision screw (about 1.5 mm gap) back and forth so that the FES sweeps both S-curve limits.
4. **[HUMAN]** Stop in the green centre band. Hardware cue: slightly off centre, one controller LED lights; right at the centre, both green and red LEDs are off.
5. **[HUMAN]** Switch the hardware stabilizer ON, then click **I Switched Stabilizer ON** to verify that the FES is flat at the centre.
6. **[HUMAN]** Click **Run Tap Test** and gently tap the desk. Confirm that the signal is sensitive on screen and that the controller LEDs blink green and red alternately. If not, switch the stabilizer OFF, retract and repeat.
7. Continue with Section 4 (scan).

---

## 3. AFM mode (cantilever and approach) [manual, Sections 5 and 10]

### 3.1 Probe base alignment and probe loading (manual, Section 5) [HUMAN]
1. Place the AFM probe on the probe base, pointing outward.
2. Adjust VCM X inside the blue region; set the VCM Z arrow inside the blue region; preset the set screw height to approx. 5.85 mm.
3. Carefully attach the probe base to the AFM head; do not let the magnets pull it forcefully.
4. Cover the AFM head with white paper and locate the shadow of the cantilever.
5. If the shadow is not visible, adjust the cantilever position (no shadow: move slightly outward; laser fully blocked: move slightly inward).
6. Verify the shadow direction: it should point opposite to the probe base.
7. Adjust the set screw to obtain the correct shadow size.
8. Final adjustment: rotate VCM Z slowly to its left limit; the shadow should first increase and cover the laser light, then shift direction.
9. Repeat as needed.

### 3.2 Focus, approach and stabilizer lock [HUMAN]
1. In the Focus & Stabilizer Assistant select **AFM Mode (Cantilever + Approach)**.
2. Set the stabilizer to OFF and DIP SW6 up (1× gain). Preset VCM Z / VCM X to 12 o'clock and align the cantilever shadow with the laser spot.
3. Click **Start Sweep Capture** and turn VCM Z back and forth to sweep the S-curve on the cantilever. Leave the FES between the limits.
4. Turn VCM Z so that the FES is near the bottom limit (stabilizer off), then click **Start Approach Monitor**.
5. Approach slowly with the three precision screws (about 10° tilt). Stop immediately on a contact alert (FES jump or oscillation amplitude change of more than 20 %).
6. Retract slowly through the rising S-curve slope; stop in the green centre band where both controller green and red LEDs are off.
7. Switch the hardware stabilizer ON, verify the lock, and run the tap test (Sensitive, LEDs blink green and red alternately). If not: stabilizer off, retract and repeat.
8. Continue with Section 4 (scan).

The approach is always done by the person. The firmware has no Z or approach command.

---

## 4. Running a scan [manual, Sections 11 and 12]

1. In **Scan Control**, choose:
   - Scan Mode: v1.3 Full-Period Sine (default) or v1.2 Trace-Only Sine.
   - Oversampling (M): 4×N (default) or 2×N (v1.3).
   - Turnaround Crop: 0 to 20 %, default 8 % (v1.3).
   - Resolution: 64×64, 128×128 (default), 256×256, or Custom (Nx 4..256 multiple of 4; Ny 1..256).
   - Target Line Rate: slider 0.5 to 155 Hz, default 20.0 Hz (firmware range 0.2 to 500 Hz).
   - ADC Prescaler: 32 (default), 16, 64, 128. ADC Avg: 1× (default), 2×, 4×.
2. If a value is marked red, correct it. **Start Scan** is blocked while a value is invalid. A warning about the estimated ceiling does not block the scan, but the scan will run slower than requested.
3. **[HUMAN]** Ask the person to confirm the imaging mode and that alignment (and, in AFM mode, approach and stabilizer lock) is complete.
4. **[HUMAN]** Click **Start Scan**. The image builds line by line. **Continuous scan** repeats the scan automatically.
5. Click **Stop** to end the scan.
6. View the result: colour map, Auto Contrast, Line Flatten and Plane Level change only the display. Use the Full-Period Sine & Phase Cut panel (v1.3) or the X Linearization and Phase panel (DVD) as needed.
7. Phase adjustment in v1.3 Full-Period Sine mode (see also [`PHASE_WORKFLOW.md`](../PHASE_WORKFLOW.md)). If the image looks distorted, or trace and retrace do not overlap, the phase lag φ needs adjusting:
   - When the scan finishes, the control software estimates φ automatically by cross-correlation. To repeat it, click **Estimate Phase (Cross-Corr)** in the **Full-Period Sine & Phase Cut (v1.3)** panel.
   - For a DVD sample, tick **Refine φ with DVD straightness**.
   - Check the **Trace (phase-cut)**, **Retrace (phase-cut)** and **Difference (T − R)** images, and the **Trace vs Retrace mismatch** value. **Re-cut** repeats the cut with the current φ.
   - Optional: tick **Apply residual DVD LUT on top** to remove a small remaining track bend.
   - φ is stored separately for each target line rate. Repeat the estimate for every line rate that is used. **Clear Stored φ** deletes all stored values.

Direct serial control, v1.3 mode: `M 1 <M>`, `C <nx> <ny> <line_us> <presc> <avg>`, check both ACKs, then, after confirmation, `S`. Stop with `E`.

Direct serial control, v1.2 mode: `M 0`, `R <0|1>`, `D <us>`, `C ...`, check ACKs, then, after confirmation, `S`.

---

## 5. DVD track calibration [manual, Section 13]

1. **[HUMAN]** Place the DVD sample with the tracks at 45° ± 30° (15° to 75°). Standard DVD pitch 0.74 µm.
2. Enter the track pitch and select the mode: 1 Scan (Isotropic X=Y), 1 Scan (Known Angle), or 2 Scans (90° Rotated X, Y).
3. Click **Analyze Current Image**.
4. Check the reported track angle, period, confidence (SNR), scale and scan area.
5. Click **Apply & Save** to store the calibration, or **Reset** to remove it.

---

## 6. Export [manual, Section 14]

1. **PNG + Scale**: image with scale, `Stromlingo_AFM_<nx>x<ny>_<timestamp>.png`, with metadata in text chunks.
2. **Raw CSV**: `Stromlingo_AFM_<nx>x<ny>_<timestamp>.csv`, with metadata in header lines starting with `#`.
3. **Gwyddion .gsf**: `Stromlingo_AFM_<nx>x<ny>_<timestamp>.gsf`.
4. **Export Settings**: `Stromlingo_FastSine_settings_<timestamp>.json` with stored calibration, linearization and phase settings.
5. **Import Settings**: restores a settings file and reloads the page.

Metadata includes software version, firmware version, export date, scan mode, resolution, target line rate, line period, ADC prescaler and averaging, and the source (instrument or simulator). From 2027.1.1, PNG and CSV metadata also include the phase lag φ (µs, degrees, samples), how φ was obtained, the line rate it belongs to, whether the residual DVD LUT was applied, the trace/retrace correlation, and the stored φ for each line rate.

Direct serial control: the agent can save the decoded samples itself. Record the same metadata (firmware version from `Q`, nx, ny, line period, ADC settings, scan mode, M) with the data.

---

## 7. Loss of connection and reconnecting [manual, Section 15]

1. A red banner shows "Connection lost" and the reason; a scan in progress is stopped; the status badge shows Disconnected.
2. **[HUMAN]** Check the USB cable and the controller.
3. **[HUMAN]** Click **Reconnect**.
4. Check the firmware badge.
5. **[HUMAN]** Repeat the alignment if the instrument or the sample was disturbed.
6. Do not restart a scan automatically.

Direct serial control: if a read or write fails or the port closes, stop sending commands, close the port, and ask the person to check the instrument before reconnecting.

---

## 8. End of session

1. Make sure no scan is running (click **Stop**, or send `E`).
2. Export the results.
3. Click **Connect USB** again to disconnect, or close the port.
4. **[HUMAN]** In AFM mode, retract the sample from the probe before switching off (distance: TBD, follow the laboratory procedure).
5. **[HUMAN]** Switch off the controller.
