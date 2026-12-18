# pdvu

![License](https://img.shields.io/badge/license-AGPL%20v3-blue)
![Language](https://img.shields.io/badge/language-C%2B%2B23-orange)

**pdvu** is a high-performance, terminal-based PDF viewer written in C++.

## Features

- Low memory footprint
    - No TUI library
    - No prefetching
    - Cache only heavy pages
- Multithreaded rendering
- Tempfile and Posix Shared Memory Transmission formats
- Page Zooming and Panning
- Text searching

## Requirements

* **macOS or Linux**
* **C compiler and C++23 compiler**
* **CMake** 3.31 or newer
* **Git**, **GNU Make**, and **pkg-config**
* **binutils** on Linux (provides the linker and optional `strip` tool); Xcode Command Line Tools on macOS
* **MuPDF** (Built as a static library)
* **Terminal Emulator** with Kitty Graphics Protocol support. E.g. `Kitty`, `Ghostty`, `Wezterm`

## Installation & Build

> Currently only supporting build from source.

`pdvu` links statically against MuPDF. You must have the MuPDF source available in the `external` directory.

The commands below work on macOS and Linux. Build on each target OS and architecture using its native toolchain.

1. **Clone the repository (with submodules):**

   ```bash
   git clone --recurse-submodules https://github.com/Eddrick-23/pdvu.git
   cd pdvu
   ```

   If you already cloned without submodules, run `git submodule update --init --recursive`.

2. **Prepare MuPDF:**

   From the project root, build the static libraries (`libmupdf.a`, `libmupdf-third.a`) with the standard release
   settings and a reduced set of bundled fonts:

   ```bash
   make -C external/mupdf -j4 libs \
     build=release \
     OUT=build/release \
     HAVE_X11=no \
     HAVE_GLUT=no \
     tofu=yes \
     tofu_cjk_ext=yes
   ```

    - Use `build=release` for normal builds or `build=small` for a smaller binary. Keep `OUT=build/release` for either
      option.
    - The font options reduce size but may limit fallback coverage in PDFs without embedded fonts.
    - Before changing build options, run `make -C external/mupdf OUT=build/release clean`.

3. **Build pdvu:**

   Run from the project root:

   ```bash
   # Configure
   cmake -S . -B build/release \
     -DCMAKE_BUILD_TYPE=Release \
     -DBUILD_TESTING=OFF

   # Build
   cmake --build build/release --target pdvu --parallel 4

   # Optional: remove local symbols (macOS and Linux)
   strip -x build/release/pdvu

   # Run
   ./build/release/pdvu /path/to/document.pdf
   ```

## [Benchmarks](benchmark/benchmarks.md)

The text-heavy PDF captures below were recorded on 18 December 2026 using an
Apple M3 Pro with 18 GB memory, macOS 15.8.3, and Ghostty 1.4.0. Measurements cover
the viewer process only, sampled every 0.5 seconds; the countdown is excluded.

The workload includes page navigation, zooming, and searches for `tree` and `the`,
with a fixed three-second wait after each search submission before exiting search.

These are single-run results using pdvu with one worker (`-j 1` / default) and
tdf 0.5.0 with `-m 1 -p 1`.
Physical footprint includes compressed/swapped memory and is not resident RAM usage.

| Viewer / captured configuration | Baseline (MiB) | Workload mean (MiB) | Sampled peak (MiB) | Post-idle (MiB) |
|---|---:|---:|---:|---:|
| pdvu, 1 worker (`-j 1` / default) | 11.41 | 22.48 | 27.55 | 27.55 |
| tdf, `-m 1 -p 1` | 97.19 | 590.28 | 1,023.08 | 297.73 |

![Text-heavy PDF physical footprint comparison including search](benchmark/graphs/auto_text_heavy.png)

See the [benchmark details](benchmark/benchmarks.md) for the PDF, phase definitions, and reproduction commands. 
The standardized settings are `pdvu -j 1` and `tdf -m 1 -p 1`. 

