# Part A: Normal ADT ccEDF Implementation

This is a standalone C implementation of cycle-conserving EDF for Phase 3 using the same input style as the earlier RTS scheduler work:

```text
<number of tasks>
<phase> <period> <wcet> <relative deadline>
...
```

`actual.txt` contains one row per task with the actual computation requirement of each invocation, measured at maximum frequency.
Decimal values are accepted. If a row has fewer values than released jobs, later jobs fall back to that task's WCET.
`frequencies.txt`, when present, contains one whitespace-separated row of
normalized frequency levels such as `0.4 0.5 0.7 0.9 1.0`. If the file is
missing, the simulator uses the default levels `0.50 0.75 1.00`.
The report includes an energy estimate using `Pactive = Pmax * f^3`, with default `Pmax=1.0 W` and `Pidle=0.0 W`.

The implementation follows the ccEDF rule from the Pillai and Shin RT-DVS paper:

- On release of `Ti`, set `Ui = Ci / Pi`.
- On completion of `Ti`, set `Ui = actual_cycles_i / Pi`.
- After each release or completion, choose the lowest available normalized frequency from `frequencies.txt` such that `sum(Ui) <= f_i / f_max`.

Build and run:

```sh
make -f ccedf.mk
./ccedf_adt input.txt actual.txt ccedf_report.txt
```

By default, the simulator runs through the task-set hyperperiod. Pass a positive fourth argument to use a shorter horizon.
Pass a fifth argument only if you want to point to a frequency file outside the current scenario folder.
