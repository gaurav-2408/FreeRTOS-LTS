# RTS Phase 3: ccEDF

This phase contains the two ccEDF implementations requested from the lecture PDF:

- `PartA_Normal_ADT_ccEDF`: standalone ADT-based ccEDF simulator.
- `PartB_FreeRTOS_ccEDF`: FreeRTOS application-level ccEDF scheduler/demo.

Both parts use the same task input format:

```text
<number of tasks>
<phase> <period> <wcet> <relative deadline>
...
```

`actual.txt` stores one row per task with the actual computation time of each invocation at maximum frequency.
Decimal actual times are supported. If a task row has fewer entries than released jobs, later jobs use that task's WCET.
Reports include an energy estimate using `Pactive = Pmax * f^3`, with default `Pmax=1.0 W` and `Pidle=0.0 W`.

From the repository root, the helper runners support individual execution:

```sh
./run_rts.sh phase2
./run_rts.sh phase3-parta
./run_rts.sh phase3-partb
```

`run_rts.sh` uses the FreeRTOS POSIX port on WSL/Linux and the MSVC-MingW port on Windows Git Bash/MSYS.
The default horizon is `0`, which means both Part A and Part B simulate through the task-set hyperperiod.
Use the same positive horizon for Part A and Part B if you want byte-for-byte identical shorter reports.

On Windows PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase2
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase3-parta
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase3-partb
```
