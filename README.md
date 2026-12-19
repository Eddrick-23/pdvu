# pdvu

![License](https://img.shields.io/badge/license-AGPL%20v3-blue)
![Language](https://img.shields.io/badge/language-C%2B%2B23-orange)

**pdvu** is a high-performance, terminal-based PDF viewer written in C++.

<img src="docs/example.png" alt="App screenshot" width="800">

## Contents

- [Features](#features)
- [Requirements](#requirements)
- [Installation & Build](#installation--build)
    - [Download a release binary](#download-a-release-binary)
    - [Build from source](#build-from-source)
- [Usage](#usage)
- [Benchmarks](#benchmarks)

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
* **Terminal Emulator** with Kitty Graphics Protocol support. E.g. `Kitty`, `Ghostty`, `Wezterm`

Building from source also requires:

* **C compiler and C++23 compiler**
* **CMake** 3.31 or newer
* **Git**, **GNU Make**, and **pkg-config**
* **binutils** on Linux (provides the linker and optional `strip` tool); Xcode Command Line Tools on macOS
* **MuPDF** (Built as a static library)

## Installation & Build

### Download a release binary

1. Open the [Releases page](https://github.com/Eddrick-23/pdvu/releases) and download an available binary matching your
   OS
   and CPU architecture. Use `macos-arm64` for Apple Silicon or the matching `linux-x86_64` for Linux with Intel/AMD.
   For different architectures, you will need to [Build from source](#build-from-source).
2. In a terminal, open the folder containing the download, rename it to `pdvu`, and make it executable. For example,
   with the macOS Apple Silicon binary:

   ```bash
   mv pdvu-v0.1.0-macos-arm64 pdvu
   chmod +x pdvu
   ./pdvu /path/to/document.pdf
   ```

### Build from source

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

## Usage

```bash
<path to pdvu> [options] /path/to/document.pdf
```

| Flag                              | Description                                                                        | Default         |
|-----------------------------------|------------------------------------------------------------------------------------|-----------------|
| `-j N`, `--jobs N`, `--threads N` | Set the number of rendering worker threads, limited to the available CPU threads.  | `1`             |
| `--ICC`                           | Enable ICC colour management. May slow down parsing.                               | Disabled        |
| `--shm`                           | Use POSIX shared memory for image transmission.                                    | Temporary files |
| `--nocache`                       | Disable pdvu's rendered-page and display-list caches. MuPDF's cache is unaffected. | Caching enabled |
| `--log`                           | Enable logging to `/tmp/pdvu.log`.                                                 | Disabled        |
| `--license`                       | Print license information and exit.                                                | —               |
| `-h`, `--help`                    | Print command-line help and exit.                                                  | —               |

> NOTE: Shared memory can theoretically be faster, but the
> [Kitty Graphics Protocol](https://sw.kovidgoyal.net/kitty/graphics-protocol/#the-transmission-medium)
> requires terminals to unlink and close POSIX shared-memory objects after reading them. The same object cannot be
> reopened by name for later transfers, so pdvu retains cached pixel data in RAM and copies it into a new shared-memory
> buffer when resending a cached page. Temporary files can be reused without this extra copy, so they are the default.
> Use `--shm` if it improves performance for your setup.

## Benchmarks

Physical memory footprint while navigating, zooming, and searching using **Introduction to Algorithms (CLRS, 3rd
edition)**. Benchmarks are done against [tdf](https://github.com/itsjunetime/tdf), another terminal pdf viewer.

| Viewer          | Workload mean (MiB) | Sampled peak (MiB) |
|-----------------|--------------------:|-------------------:|
| `pdvu -j 1`     |               22.48 |              27.55 |
| `tdf -m 1 -p 1` |              590.28 |           1,023.08 |

![CLRS physical footprint comparison](benchmark/graphs/auto_text_heavy.png)

Single run per viewer; viewer process only, excluding Ghostty.
[Full results, setup, and methodology](benchmark/benchmarks.md).

