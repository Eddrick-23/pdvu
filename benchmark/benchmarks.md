# Benchmarks
Memory measurements cover the viewer process only. Ghostty's rendering, textures,
and image caching are outside this measurement.

## Text-heavy PDF results

Captured on 18 December 2026 with an Apple M3 Pro, 18 GB memory, macOS 15.8.3,
and Ghostty 1.4.0. The document was **CLRS, third edition**
([PDF](https://www.cs.mcgill.ca/~akroit/math/compsci/Cormen%20Introduction%20to%20Algorithms.pdf)),
5,726,585 bytes (5.46 MiB), 1,313 pages.

These results use **one capture per viewer**, with pdvu using one worker
(`-j 1` / default) and tdf 0.5.0 using `-m 1 -p 1`.

The workload includes navigation, zooming, and two searches: `tree`, followed
later by `the`. Each query is submitted, followed by a fixed three-second wait,
then cleared before navigation continues. This wait is not a search-completion
check. The full sequence is in [auto_script.py](auto_script.py).

| Viewer / captured configuration | Baseline (MiB) | Workload mean (MiB) | Sampled peak (MiB) | Post-idle (MiB) |
|---|---:|---:|---:|---:|
| pdvu, 1 worker (`-j 1` / default) | 11.41 | 22.48 | 27.55 | 27.55 |
| tdf, `-m 1 -p 1` | 97.19 | 590.28 | 1,023.08 | 297.73 |

Both captures contain four baseline samples and ten idle samples. The pdvu capture
contains 178 workload samples; the tdf capture contains 180. Physical footprint
includes charged compressed/swapped memory and should not be read as resident RAM
usage.

![Text-heavy PDF physical footprint comparison including search](graphs/auto_text_heavy.png)

## Standardized settings

```bash
./build/release/pdvu -j 1 "samples/Cormen Introduction to Algorithms.pdf"
samples/bin/tdf -m 1 -p 1 "samples/Cormen Introduction to Algorithms.pdf"
```

Launch each viewer separately. Use release builds, pdvu's default enabled cache
and tempfile transmission, and the same Ghostty window, font size, and display
scaling. Start a fresh viewer process on page 1 for each capture.

The fixed keyboard sequence exercises each viewer's own zoom, navigation, and
search behaviour; it does not enforce identical rendered pixel dimensions.

## Automated physical footprint benchmark

Run `uv run benchmark/auto_script.py --trackmem pdvu` (or replace `pdvu` with `tdf`),
then focus the viewer during the five-second countdown. Memory is sampled every
0.5 seconds and reported in MiB (1,048,576 bytes):

- **Baseline:** mean over a two-second idle window after the countdown, before any keyboard actions.
- **Workload mean:** mean of samples during the keyboard sequence, including the search waits and other pauses.
- **Sampled peak:** highest sample across baseline, workload, and post-idle phases.
- **Post-idle memory:** final sample during a five-second idle window after the final keyboard action.

The CSV and summary exclude the starting countdown and ending countdown. CSV time
starts at the baseline window, and each row records its phase and whether that
phase completed. Interrupted phases report N/A for their mean or final value;
the sampled peak still covers the available measured samples.

Raw footprint JSON retains all samples and includes the measurement phase timestamps.
CSV columns are `time`, `physical_footprint_mib`, `phase`, and `phase_complete`.
The graph script uses this format; older captures need to be rerun because they
do not record the phase boundaries. Baseline and idle windows are only added when
`--trackmem` is enabled.
