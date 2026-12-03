# Ouroboros

A coding agent that improves its own design, and a testbed that says honestly whether the improvement is real.

The task agent is a LangGraph graph around a local model (Qwen3.8 27B on llama.cpp). It gets a small broken C or
C++ project and at most six attempts to make it build and pass its tests. A second, stronger model, the improver,
reads the full record of every run and proposes a new design for the agent: its prompts, edit format, wiring,
retry steps, skills, and an executable hook. A design is kept only on evidence, and a gain counts only if it
holds on tasks the search never saw.

## What is measured, and how

- **The judge is a compiler and tests.** A run is solved only when the project builds, passes its visible tests,
  and passes hidden tests the agent never sees. No model grades anything.
- **66 tasks in three disjoint sets** (`tasks/splits.json`): 12 development tasks the search scores designs on,
  21 selection tasks for the gate, and 33 untouched tasks that are run once, at the end. Every task passes a
  fairness check (`ouroboros/check_tasks.py`): the broken project fails, the reference solution passes, and a fix
  that only satisfies the visible tests fails the hidden ones.
- **The gate** (`ouroboros/gate.py`) compares a design with the plain agent task by task. A task the plain agent
  always solved and the design never does blocks promotion, whatever else the design wins. Losses count double.
- **A do-nothing control**: the plain agent against itself with fresh seeds, to show how far noise alone moves
  the score.
- **imp@k** (`experiments/imp_at_k.py`): the improver may rewrite its own method. Whether that rewriting helps is
  tested by running the default method and an evolved method, both frozen, from the same starting agent with the
  same budget, and comparing what each one gains and loses per round.

## The loop

`ouroboros/search.py` describes one round in full. In short:

1. The workspace is refreshed with every design, every run, and solved and failed runs of the same task side by
   side (`ouroboros/workspace.py`).
2. The improver reads it with file tools and replies with a new design and the design it built on.
3. The design is checked, dry-run with no model, then run on three trial tasks. A design that collapses there is
   screened out before the full set is spent on it.
4. The design is scored on the development tasks. Its score is a vector, solved runs per task, and it is kept
   when no earlier design matches or beats it on every task, so a specialist is kept (`ouroboros/archive.py`).
5. Every few rounds two designs that lead on different tasks are merged.

Around the loop:

- **Solver tools** (`ouroboros/solver_tools.py`): the task agent can search the project, read a slice of a file,
  run one test, and read back earlier logs and file versions, all inside the sandbox.
- **Working memory** (`ouroboros/memory.py`): output the model has already seen is collapsed to a pointer without
  touching earlier messages, and the facts behind a failure (the compiler error with its source, the failing
  test's body) are put next to the edit.
- **Skill bank** (`ouroboros/skillbank.py`): rules the improver wrote persist across rounds and runs with a record
  of the tasks won and lost where each one fired. Rules that do harm, or never fire, are retired.

## Running it

Everything runs in WSL (Ubuntu 24.04) with Python in `~/ouroboros-venv`, and every build and test runs in a
sandbox with no network (`ouroboros/sandbox.py`).

```
./wsl.sh -m pytest -q tests                    # the whole suite on CPU, scripted models, real builds
./wsl.sh -m ouroboros.check_tasks              # the fairness check over every task
./wsl.sh -u experiments/baseline.py --split dev --seeds 0,1
./wsl.sh -u experiments/improve.py --rounds 20  # rounds, gate, untouched tasks, control
./wsl.sh -u experiments/imp_at_k.py --k 8 --evolved-from results/main/archive.json --gate
```

The model server is chosen by `OUROBOROS_PROFILE`: `bounded` (default, 32K window) or `native` (the model's full
262K window, about ten times slower on a 32 GB card).

## Results so far

The plain agent solves 18 of 24 development runs (12 tasks, two seeds) with Qwen3.8 27B on the bounded profile.
Results of the search, the gate and the untouched tasks are written under `results/` as they are produced.

## References

The papers this work draws on, each checked against arxiv.org, are listed in `docs/REFERENCES_VERIFIED.md`.
