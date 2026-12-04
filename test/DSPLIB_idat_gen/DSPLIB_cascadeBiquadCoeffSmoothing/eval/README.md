# Critical evaluation of the smoothing path (PDaSEN, linear ramp)

Python only, not part of the C build, the nightly or `gen_data.py -a`. Run from this folder:

    python3 run_eval.py            # all suites, about 1 minute; exit status 1 if a criterion fails
    python3 run_eval.py stab tv    # selected suites: sanity target freq time stab tv

The scripts run the kernel's own model (`../cascadeBiquadCoeffSmoothing.py`, float32, the C operation order), not a
separate fp64 copy, so they check what the C code computes. Fixed seeds. The baseline column is the old CBHP path
(5 raw coefficients interpolated linearly, then `convertStage`), on the same linear schedule, so the comparison
isolates the path (PDaSEN against direct form) and not the timing. The kernel outputs both formats; the sanity suite
runs both, the other suites use HP output (what CBHP filters with). Direct form output in fp32 cannot hold poles
closer to z = 1 than about 1e-7 at every point of a ramp, which is why the near-DC DF test cases start at 10 Hz.

Origin: the interpolation study of 2026-12-02 (Kalinichenko, "Smooth and safe parameter interpolation of biquadratic
filters in audio applications", DAFx-06). Dropped from the study: PDaLN, LDSEN and the paper's two-segment path
(not better than PDaSEN), and the exponential and linMean timings (the kernel ramp is linear).

| Suite | What it checks | Criterion |
|---|---|---|
| sanity | ends exact and length N for HP and DF output; sliding-edge numerator equals the paper's eq. 15; H(1), H(-1) equal the interpolated g1, g2; HP from the parameters equals the McGrath mapping; no fp64 intermediate leaves the stability triangle | exact / below 1e-7 / zero |
| target | the filter rebuilt from fp32 parameters matches `convertStage(raw)` (the kernel writes the latter on the last step, so a settled ramp is bit-identical to a one-shot load) | within 0.1 dB at p99 |
| freq | frozen peak overshoot above the end points' peak, and block-to-block change of the response, over six pair classes | p99 overshoot below the recorded bound and not worse than the baseline + 0.5 dB |
| time | HP recursion on tones and noise with the kernel's per-block coefficients: tone overshoot, splatter (the transient a step injects), noise peak against the end filters' l1 bound | splatter not worse than the baseline + 1 dB; noise peak within the l1 bound |
| stab | fp32 stability of every ramp point, cutoffs 1-200 Hz, Q 0.5-10: 4000 single ramps and 3000 x 8 chained mid-ramp retargets | 0 unstable points, pole radius below 1 |
| tv | growth of the McGrath state along the ramp, relative to the end filters' own (1 = nothing added); the normal-form identity T^-1 A T | at most 1.2; identity to 1e-6 |

Recorded results (2026-12-03, 20 ms ramp = 30 blocks at 48 kHz / 32 samples; `tv` uses a 208-block ramp):

- freq, p99 overshoot, kernel against baseline: random 2.4 / 13.5 dB, lowHpf 0.02 / 9.4, highQ 0.16 / 1.4, realComplex
  0.00 / 10.0, cascade4 12.9 / 18.7, cascade8 37.7 / 47.1.
- stab: kernel 0 of 124000 single-ramp points and 0 of 725942 chained points unstable (max radius 0.9999966, smallest
  margin 2.3e-8); baseline 410 and 310.
- time, noise peak over the l1 bound: cascade4 kernel 0.42 against baseline 4.2.
- tv: the ramp adds no growth beyond the end filters' own (at most 1.00).

Caveats: frozen and time-domain measures, not a listening test; RBJ and Butterworth designs, not product filters; one
block size (32) and ramp length (30 blocks) for freq, time and stab. A shorter ramp (for example 2 blocks) makes
every path jump more; `smoothingCoeff` sets the trade-off.
