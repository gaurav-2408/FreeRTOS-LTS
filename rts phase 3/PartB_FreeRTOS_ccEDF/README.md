# Part B: FreeRTOS ccEDF Implementation

This example implements cycle-conserving EDF as a deterministic FreeRTOS-hosted simulation task.
It uses the same ccEDF ADT engine as Part A so the report output matches Part A exactly for the same `input.txt`, `actual.txt`, and horizon.

The policy follows the lecture PDF:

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
The report is written to `ccedf_report.txt`.
It includes an energy estimate using `Pactive = Pmax * f^3`, with default `Pmax=1.0 W` and `Pidle=0.0 W`.

Build from this directory:

```sh
cmake -S . -B build
cmake --build build
```

Run from this directory or from `build`; the demo checks both `input.txt` and `../input.txt`.
By default, the demo runs through the task-set hyperperiod. Define `CCEDF_SIM_HORIZON_MS` to a positive value to use a shorter horizon.

For identical output with Part A, run both with the same horizon.
