# Part B: FreeRTOS ccEDF Implementation

This example implements cycle-conserving EDF as a FreeRTOS application-level scheduler.

The policy follows the lecture PDF:

- On task release, `Ui = Ci / Pi`.
- On task completion, `Ui = actual_cycles_i / Pi`.
- After every release or completion, the scheduler selects the lowest normalized frequency in `{ 0.50, 0.75, 1.00 }` whose capacity covers `sum(Ui)`.

The demo reads the same input style used by Phase 3 Part A:

```text
<number of tasks>
<phase> <period> <wcet> <relative deadline>
...
```

`actual.txt` has one row per task, with actual computation requirements for successive invocations at maximum frequency.

Build from this directory:

```sh
cmake -S . -B build
cmake --build build
```

Run from this directory or from `build`; the demo checks both `input.txt` and `../input.txt`.

On a real board, replace the print-only frequency hook in `main.c` with the target DVFS driver call.
