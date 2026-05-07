# Part B: FreeRTOS ccEDF Implementation

This example runs cycle-conserving EDF from inside a dedicated FreeRTOS task.
It reuses the same ccEDF engine as Part A so the scheduling policy matches the
paper exactly while still being hosted by a FreeRTOS application.

The policy follows the ccEDF rule from the Pillai and Shin RT-DVS paper:

- On task release, `Ui = Ci / Pi`.
- On task completion, `Ui = actual_cycles_i / Pi`.
- After every release or completion, the scheduler selects the lowest normalized frequency in `{ 0.50, 0.75, 1.00 }` whose capacity covers `sum(Ui)`.

The demo reads the same input files used by Phase 3 Part A:

```text
<number of tasks>
<phase> <period> <wcet> <relative deadline>
...
```

`actual.txt` has one row per task, with actual computation requirements for successive invocations at maximum frequency.
Decimal values are accepted. If a row has fewer values than released jobs, later jobs fall back to that task's WCET.
`frequencies.txt`, when present, contains one whitespace-separated row of
normalized frequency levels. If the file is omitted, the demo uses the default
levels `0.50 0.75 1.00`.
The report is written to `ccedf_report.txt`.
It includes an energy estimate using `Pactive = Pmax * f^3`, with default `Pmax=1.0 W` and `Pidle=0.0 W`.

Build from this directory:

```sh
cmake -S . -B build
cmake --build build
```

Run from this directory or from `build`; the demo checks both `input.txt` and
`../input.txt`. By default, the demo runs through the task-set hyperperiod.
Pass an optional first argument to choose a shorter horizon in milliseconds:

```sh
./ccedf_demo 20
```

An optional second argument overrides the report path. The legacy
`CCEDF_SIM_HORIZON_MS` define is still accepted as a fallback when no horizon
argument is provided.

Because Part B reuses the same core engine as Part A, both parts should produce
the same report for the same inputs and horizon.
