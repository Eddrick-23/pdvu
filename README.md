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

The following pdfs were used for testing

* Text
  heavy: [CLRS 3rd edition](https://www.cs.mcgill.ca/~akroit/math/compsci/Cormen%20Introduction%20to%20Algorithms.pdf),
  5.5mb, 1313 pages
* Image
  heavy: [Principles of Marketing 5th edition](https://api.pageplace.de/preview/DT0400.9781292443805_A44086878/preview-9781292443805_A44086878.pdf),
  164.6mb, 743 pages. (Note that link goes to a free preview sample, not the one used in benchmarks)

Viewers used

* Preview GUI viewer on Mac, Version 11.0 (1069.7.1)
* [tdf](https://github.com/itsjunetime/tdf) TUI viewer, Version 0.5.0, with -p 1 to limit prerendering
* pdvu with caching enabled, tempfile based transmission, 1 worker thread

Test Machine:

- Chip:    Apple M3 Pro
- Total Number of Cores: 11 (5 performance and 6 efficiency)
- Memory: 18 GB
- Software Version: Sequoia 15.7.1

This is an automated benchmark using a python script with predifined inputs and the **physical memory footprint**
measured at 0.5s intervals using the [footprint](https://www.unix.com/man_page/osx/1/footprint/) cli tool on macos.

Why not measure RSS? This [video](https://developer.apple.com/videos/play/wwdc2018/416/) covers memory in depth, but the
main idea is we want to know the physical footprint which consists of dirty memory + compressed memory (i.e. memory that
cannot be reclaimed by the system)

![image heavy benchmark](benchmark/graphs/auto_image_heavy.png)
![text heavy benchmark](benchmark/graphs/auto_text_heavy.png)

<table>
<tr>
<td>

## Auto test (Image heavy)

|         | MIN    | MAX     | Mean   |
|---------|--------|---------|--------|
| pdvu    | 68.69  | 309.38  | 225.03 |
| tdf     | 101.08 | 1216.33 | 858.80 |
| preview | 194.72 | 840.07  | 470.36 |

</td>
<td>

## Auto test (Text heavy)

|         | MIN    | MAX    | Mean   |
|---------|--------|--------|--------|
| pdvu    | 11.03  | 21.14  | 18.54  |
| tdf     | 75.47  | 824.22 | 567.19 |
| preview | 288.21 | 788.07 | 571.49 |

</td>
</tr>
</table>

