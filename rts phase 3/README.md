# RTS Phase 3: ccEDF

This phase contains two ccEDF implementations aligned with the Pillai and Shin
RT-DVS paper:

- `PartA_Normal_ADT_ccEDF`: standalone ADT-based ccEDF simulator.
- `PartB_FreeRTOS_ccEDF`: FreeRTOS application-level ccEDF scheduler/demo.

Both parts use the same task input format:

```text
<number of tasks>
<phase> <period> <wcet> <relative deadline>
...
```

The preferred scenario layout is one folder per problem instance:

- `input.txt`: task set definition
- `actual.txt`: one row per task with the actual computation time of each invocation at maximum frequency
- optional `frequencies.txt`: one whitespace-separated row of normalized frequency levels

If `frequencies.txt` is omitted, the engine falls back to the default levels `0.50 0.75 1.00`.
Decimal actual times are supported. If a task row has fewer entries than released jobs, later jobs use that task's WCET.
Reports include an energy estimate using `Pactive = Pmax * f^3`, with default `Pmax=1.0 W` and `Pidle=0.0 W`.

From the repository root, the helper runners support individual execution:

```sh
./run_rts.sh phase2
./run_rts.sh phase3-parta
./run_rts.sh phase3-partb
./run_rts.sh phase3-parta 0 "rts phase 3/Question5_Hyperperiod"
./run_rts.sh phase3-partb 0 "rts phase 3/Question5_Hyperperiod"
```

`run_rts.sh` uses the FreeRTOS POSIX port on WSL/Linux and the MSVC-MingW port on Windows Git Bash/MSYS.
The default horizon is `0`, which means both Part A and Part B simulate through the task-set hyperperiod.
If you pass a positive horizon, both runners forward it as a runtime argument instead.
Part A remains the standalone reference model. Part B runs the same ccEDF
engine from inside a FreeRTOS task so the policy is exercised in a FreeRTOS
application while keeping the report deterministic on the host ports.

On Windows PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase2
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase3-parta
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase3-partb
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase3-parta -ScenarioDir ".\rts phase 3\Question5_Hyperperiod"
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase3-partb -ScenarioDir ".\rts phase 3\Question5_Hyperperiod"
```
