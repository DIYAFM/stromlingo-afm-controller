# Phase adjustment workflow: Strømlingo FastSine 2027.1.1

This note describes how to correct the phase lag φ between the commanded X motion and the recorded signal in Strømlingo FastSine 2027.1.1, so that the trace and retrace images are aligned and the DVD tracks are straight. The phase functions, controls and defaults are the same as in Strømlingo FastSine 2027.1.

## Background

In "v1.3 Full-Period Sine" mode the firmware samples the signal at uniform time intervals over the whole sine period (trace and retrace) and streams the full-period data to the control software. The control software finds the turnaround phase φ and cuts the full-period data into a trace image and a retrace image that are mapped onto uniform physical X positions. If φ is wrong, the cut is shifted, trace and retrace no longer overlap, and diagonal DVD tracks appear bent or doubled.

φ depends on the line rate. The control software stores one φ per target line rate (rounded to 0.1 Hz) in the browser, together with the number of samples per period M. A stored φ is reused for the live preview of the next scan at the same line rate only if M is the same. Estimate φ again whenever the line rate changes.

## Procedure

1. Connect the controller (**Connect USB**) and align the focus with the Focus and Stabilizer Assistant.
2. In **Scan Control**, set **Scan Mode** to **v1.3 Full-Period Sine (uniform-time phase cut)**. This is the default.
3. Choose **Oversampling (M)** (default 4×N, maximum 1024) and **Turnaround Crop (%)** (default 8 %).
4. Choose the **Resolution** and the **Target Line Rate (Hz)**.
5. Place a DVD with diagonal tracks as the sample and click **Start Scan**.
6. When the scan finishes, the control software estimates φ automatically by cross-correlation. To repeat the estimate, click **Estimate Phase (Cross-Corr)** in the **Full-Period Sine & Phase Cut (v1.3)** panel.
7. For a DVD sample, tick **Refine φ with DVD straightness**. The estimate is repeated and φ is adjusted to minimise the bend of the tracks in the trace and retrace images.
8. Check the result in the same panel:
   - **Trace (phase-cut)**, **Retrace (phase-cut)** and **Difference (T − R)** images: trace and retrace should show the same features at the same positions, and the difference image should show little structure.
   - **Phase lag φ (µs / deg)**, **Row spread (±IQR/2)**, **Trace vs Retrace mismatch** (RMS, NRMSE and correlation r) and **Track bend**.
   - **Re-cut** repeats the cut with the current φ and crop.
9. If a small residual bend remains, tick **Apply residual DVD LUT on top**. The residual linearization is applied to the phase-cut trace, and **Track bend (phase-cut → +LUT)** shows the bend before and after.
10. Export the result with **PNG + Scale** or **Raw CSV**. From 2027.1.1 the metadata includes φ, the line rate, whether DVD refinement and the residual LUT were used, and the stored φ for each line rate.
11. Repeat steps 4 to 10 for every other line rate that will be used.

**Clear Stored φ** deletes the stored φ values for all line rates. **Export Settings** and **Import Settings** save and restore the stored φ values together with the other stored settings.

## Notes

- The v1.2 controls **Measure phase lag**, **Apply phase compensation** and **Clear compensation** in the **X Linearization and Phase (DVD)** panel belong to the "v1.2 Trace-Only Sine" mode and are not part of this workflow.
- The phase workflow has been checked in a desktop browser with the built-in simulator. It has not yet been re-verified on the instrument with this release.
