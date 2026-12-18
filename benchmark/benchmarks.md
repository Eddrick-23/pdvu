# Benchmarks

## Results

Recorded on 18 December 2026, with one run per viewer. All values are physical
footprint in **MiB**.

| Viewer | Baseline | Workload mean | Sampled peak | Post-idle |
|---|---:|---:|---:|---:|
| `pdvu -j 1` | 11.41 | 22.48 | 27.55 | 27.55 |
| `tdf -m 1 -p 1` | 97.19 | 590.28 | 1,023.08 | 297.73 |

![CLRS physical footprint comparison](graphs/auto_text_heavy.png)

## Setup

| Item | Configuration |
|---|---|
| Document | [CLRS PDF](https://www.cs.mcgill.ca/~akroit/math/compsci/Cormen%20Introduction%20to%20Algorithms.pdf), 1,313 pages, 5.46 MiB |
| Hardware | Apple M3 Pro, 18 GB memory |
| Software | macOS 15.8.3, Ghostty 1.4.0, tdf 0.5.0 |
| pdvu settings | One worker, caching enabled, default tempfile transmission |

## Method

The [scripted workload](auto_script.py) navigates pages, zooms, and text searching. Each search is submitted, given a fixed three-second wait, then
cleared before navigation continues.

Memory is sampled every 0.5 seconds with macOS `footprint`, excluding the countdown:

- **Baseline:** mean during two seconds of idle before the workload.
- **Workload mean:** mean during all scripted actions and pauses.
- **Sampled peak:** highest sample across all measured phases.
- **Post-idle:** final sample after five seconds of idle following the workload.

Measurements cover the viewer process, excluding Ghostty. Physical footprint
includes compressed/swapped memory; it is not resident RAM usage. 
> Note: The fixed inputs do not guarantee identical render sizes(likely marginal difference) or completed searches (script interval adjusted to ensure renders are not skipped visually).

## Reproduce

Use release builds and a fresh viewer on page 1 for each run. Keep the Ghostty
window size, font size, and display scaling the same. Launch one viewer at a time:

```bash
./build/release/pdvu -j 1 "samples/Cormen Introduction to Algorithms.pdf"
samples/bin/tdf -m 1 -p 1 "samples/Cormen Introduction to Algorithms.pdf"
```

From another terminal, run the benchmark for that viewer, then focus the PDF window
during the five-second countdown:

```bash
uv run benchmark/auto_script.py --trackmem pdvu  # replace pdvu with tdf for the other run
```
