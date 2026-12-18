# Benchmarks
NOTE: Memory usage for TUI tools (tdf, pdvu) reflects process-only usage. The display overhead (rendering textures, window management) is offloaded to the host Terminal Emulator. In contrast, Preview figures include the full GUI stack cost, which may add extra memory overhead.

## Automated physical footprint benchmark

Run `uv run benchmark/auto_script.py --trackmem pdvu` (or replace `pdvu` with `tdf`),
then focus the viewer during the five-second countdown. The keyboard sequence is
unchanged. Memory is sampled every 0.5 seconds and reported in MiB (1,048,576 bytes):

- **Baseline:** mean over a two-second idle window after the countdown, before any keyboard actions.
- **Workload mean:** mean of samples during the keyboard sequence, including its existing pauses.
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
