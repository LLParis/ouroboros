# References verified against arxiv.org

Checked 2026-12-03 by fetching `https://arxiv.org/abs/<id>` for each id (all 44 returned HTTP 200 on the first try; no fallback to export.arxiv.org was needed). Title, authors and date are read from the page's own citation metadata; the date is the v1 submission date. Status covers identity only (page exists, title and first author match the claim). Claimed numbers and mechanisms were checked against the abstract only, not the paper body.

Counts: VERIFIED 44, MISMATCH 0, NOT FOUND 0, UNVERIFIED 0.

| id | status | real title | first author | date | note |
|---|---|---|---|---|---|
| 2603.28052 | VERIFIED | Meta-Harness: End-to-End Optimization of Model Harnesses | Yoonho Lee | Mar 2026 | 6 authors (Lee, Nair, Zhang, Lee, Khattab, Finn). Claimed "76.4% TerminalBench-2 with Opus 4.6": not in abstract. |
| 2603.19461 | VERIFIED | Hyperagents | Jenny Zhang | Mar 2026 | Real title is just "Hyperagents"; DGM-H is the system name in the abstract. Claimed "imp@50": not in abstract. |
| 2505.22954 | VERIFIED | Darwin Godel Machine: Open-Ended Evolution of Self-Improving Agents | Jenny Zhang | May 2025 | Both claimed number pairs are in the abstract. |
| 2510.21614 | VERIFIED | Huxley-Gödel Machine: Human-Level Coding Agent Development by an Approximation of the Optimal Self-Improving Machine | Wenyi Wang | Oct 2025 | 8 authors, last is Schmidhuber. Clade metaproductivity (CMP) is in the abstract. |
| 2504.15228 | VERIFIED | A Self-Improving Coding Agent | Maxime Robeyns | Apr 2025 | "SICA" does not appear in the title or abstract. Abstract: 17% to 53% on a random subset of SWE Bench Verified. |
| 2511.13646 | VERIFIED | Live-SWE-agent: Can Software Engineering Agents Self-Evolve on the Fly? | Chunqiu Steven Xia | Nov 2025 | 77.4% SWE-bench Verified is in the abstract. |
| 2507.19457 | VERIFIED | GEPA: Reflective Prompt Evolution Can Outperform Reinforcement Learning | Lakshya A Agrawal | Jul 2025 | Abstract says "up to 35x fewer rollouts". "Per instance" Pareto frontier: not in abstract. |
| 2509.19349 | VERIFIED | ShinkaEvolve: Towards Open-Ended And Sample-Efficient Program Evolution | Robert Tjarko Lange | Sep 2025 | 3 authors. |
| 2610.22791 | VERIFIED | Self-Evolving Coding Agents via Harness-Policy Optimization | Zhepei Wei | Oct 2026 | Self-HPO is in the abstract. Claimed "61.0% -> 69.5%": not in abstract. The abstract states 57.8% -> 64.8% average resolve rate for Qwen3.5-35B-A3B. |
| 2609.06396 | VERIFIED | MetaRSI / RSI2: A Meta-Recursive Self-Improving System for Recursive Self-Improving Systems Themselves | Zihan Tan | Sep 2026 | 31 authors. |
| 2609.14857 | VERIFIED | ModularRSI: Modular and Generalizable Recursive Harness Self-Improvement | Siwei Wu | Sep 2026 | 15 authors. |
| 2610.26770 | VERIFIED | HarnessPro: Recursive Harness Self-Improvement with Pareto Optimization for Performance-Cost Trade-offs | Zhuoshi Pan | Oct 2026 | 9 authors. |
| 2608.08311 | VERIFIED | Ouroboros: A Self-Developing Frontier Coding Agent with Reviewed Core Evolution | Anton Razzhigaev | Aug 2026 | 6 authors. |
| 2605.30621 | VERIFIED | Harness Updating Is Not Harness Benefit: Disentangling Evolution Capabilities in Self-Evolving LLM Agents | Minhua Lin | May 2026 | 17 authors. |
| 2611.33519 | VERIFIED | PRECEPT: Security Self-Improvement of Coding Agents via Evolving Principles | Keyan Guo | Nov 2026 | 4 authors. Claimed "rules delivered at edit time": not in abstract. |
| 2610.00650 | VERIFIED | Self-Evolving Coding Rules for AI Coding Agents | Zhengyuan Jiang | Sep 2026 | v1 submitted 30 Sep 2026. RuleEvolve is the framework name in the abstract. |
| 2607.13091 | VERIFIED | Self-Improving AI Coding Agents Through Accumulated Behavioral Rules: A Closed-Loop Framework | Aditya Aggarwal | Jul 2026 | 2 authors. Full title has the subtitle. |
| 2602.08234 | VERIFIED | SkillRL: Evolving Agents via Recursive Skill-Augmented Reinforcement Learning | Peng Xia | Feb 2026 | 13 authors. |
| 2509.25140 | VERIFIED | ReasoningBank: Scaling Agent Self-Evolving with Reasoning Memory | Siru Ouyang | Sep 2025 | 17 authors. |
| 2504.07952 | VERIFIED | Dynamic Cheatsheet: Test-Time Learning with Adaptive Memory | Mirac Suzgun | Apr 2025 | 5 authors. |
| 2510.23601 | VERIFIED | Alita-G: Self-Evolving Generative Agent for Agent Generation | Jiahao Qiu | Oct 2025 | 12 authors. |
| 2607.05378 | VERIFIED | CompactionRL: Reinforcement Learning with Context Compaction for Long-Horizon Agents | Yujiang Li | Jul 2026 | 5 authors. |
| 2607.14159 | VERIFIED | MemoHarness: Agent Harnesses That Learn from Experience | Yue Huang | Jul 2026 | 10 authors. |
| 2609.01437 | VERIFIED | HarnessDev: Can LLMs Create and Evolve Their Own Agent Harness? | Yuhao Wu | Sep 2026 | 19 authors. |
| 2507.00014 | VERIFIED | SWE-Bench-CL: Continual Learning for Coding Agents | Thomas Joshi | Jun 2025 | v1 submitted 13 Jun 2025 although the id is 2507. |
| 2608.03392 | VERIFIED | Self-Evolving Coding Agents | Hao Zhou | Aug 2026 | The real title has no "Survey"; the abstract says it is a survey. |
| 2611.37168 | VERIFIED | What Improves, Who Drives It: A Roadmap Towards Reliable Recursive Self-Improvement | Zhaoxu Liu | Nov 2026 | 15 authors. Claimed "imp@k": not in abstract. |
| 2610.09239 | VERIFIED | The Winner's Curse in LLM Self-Improvement Loops: Selection Noise, Lock-in, and Acceptance Rules | Litao Hu | Oct 2026 | 2 authors (Hu, Tang). 13 to 20 points with 16 selection items is in the abstract. |
| 2607.14004 | VERIFIED | Do Agent Optimizers Compound? A Continual-Learning Evaluation on Terminal-Bench 2.0 | Wenxiao Wang | Jul 2026 | 3 authors. RELAI-VCL is in the abstract. |
| 2609.36043 | VERIFIED | SAGE: A Statistical Acceptance Gate for Self-Evolving Agents | Yihao Wang | Sep 2026 | 9 authors. |
| 2606.08106 | VERIFIED | PACE: Anytime-Valid Acceptance Tests for Self-Evolving Agents | Zayx Shawn | Jun 2026 | Single author. |
| 2607.24300 | VERIFIED | Self-Authored Verification Is Unreliable in Heuristic Self-Improving Agents | Diandian Guo | Jul 2026 | 6 authors. SEAL is in the abstract. |
| 2607.13083 | VERIFIED | Phantom Guardrails: When Self-Improving Agent Harnesses Fix Failures That Never Happened | Su Wang | Jul 2026 | 8 authors. |
| 2609.00069 | VERIFIED | Auditing Harness Tampering in Self-Improving Agents | Xing Wang | Aug 2026 | v1 submitted 30 Aug 2026 although the id is 2609. |
| 2603.15976 | VERIFIED | An Agentic Evaluation Framework for AI-Generated Scientific Code in PETSc | Hong Zhang | Mar 2026 | 7 authors; Le Chen is 4th of 7 (not last). |
| 2608.31057 | VERIFIED | Measure Before You Manage: Evaluating Agent Working Memory in Coding Agents | Le Chen | Aug 2026 | 9 authors. |
| 2609.32256 | VERIFIED | LAM: Efficient Lossy Agent Memory Framework With A Retrieval-Score Error Bound | Baixi Sun | Sep 2026 | 13 authors; Le Chen is 2nd. |
| 2607.15388 | VERIFIED | Precise but Uncoupled: Reviewer Precision Does Not Guarantee Critique Uptake in Multi-Agent Math Reasoning | Chih-Hsuan Yang | Jul 2026 | 10 authors; Le Chen is 6th. |
| 2605.24279 | VERIFIED | ContextEcho: A Benchmark for Persona Drift in Long Agentic-Coding Sessions | Xianzhong Ding | May 2026 | 6 authors; Le Chen is 5th. |
| 2604.03088 | VERIFIED | SkVM: Revisiting Language VM for Skills across Heterogenous LLMs and Harnesses | Le Chen | Apr 2026 | 4 authors (Chen, Feng, Xia, Haibo Chen). Shares no coauthor with the other Le Chen papers here; same person not confirmed. |
| 2608.25124 | VERIFIED | FABRICA: Agentic CUDA-to-CSL Translation and Optimization for Wafer-Scale Systems | Yuebo Luo | Aug 2026 | 6 authors; Le Chen is last. |
| 2608.06791 | VERIFIED | HLSmith: An Expert-Guided Agentic Framework for C/C++-to-HLS Translation | Yuebo Luo | Aug 2026 | 7 authors; Le Chen is 4th. |
| 2610.03797 | VERIFIED | WAMJET: A Harness for World Action Model Acceleration | Le Chen | Oct 2026 | 7 authors (with Schölkopf, Büchler). Shares no coauthor with the other Le Chen papers here; same person not confirmed. |
| 2606.09774 | VERIFIED | Auto-Configuring Scientific Simulators with Lightweight Coding-Agent Adapters | Matthew Ho | Jun 2026 | "SIGA" is the adapter's name in the abstract, not the title. Cite the real title. |

## Corrections to carry into the report

- **2610.22791 (Self-HPO):** the claimed 61.0% -> 69.5% is not in the abstract. The abstract gives 57.8% -> 64.8% average resolve rate across three coding benchmarks for Qwen3.5-35B-A3B.
- **2603.28052 (Meta-Harness):** "76.4% TerminalBench-2 with Opus 4.6" is not in the abstract; the abstract only says discovered harnesses beat the best hand-engineered baselines on TerminalBench-2. Note that 76.4% does appear in the abstract of 2607.14004, where it is RELAI-VCL's lifelong average pass rate, so check the Meta-Harness paper body before citing that figure for Meta-Harness.
- **2603.19461 (Hyperagents):** "imp@50" is not in the abstract. Cross-domain transfer of meta-level improvements is.
- **2611.37168 (roadmap survey):** "imp@k" is not in the abstract.
- **2611.33519 (PRECEPT):** "rules delivered at edit time" is not in the abstract.
- **2507.19457 (GEPA):** the abstract says "up to 35x fewer rollouts" and mentions a Pareto frontier of its own attempts; "per instance" is not in the abstract.
- **Titles to fix:** 2606.09774 is not titled "SIGA"; 2608.03392 has no "Survey" in the title; 2603.19461 is titled only "Hyperagents"; 2504.15228 never uses "SICA" in title or abstract.
- **Author identity:** the abs pages show no affiliations. The Le Chen on 2604.03088 (SkVM) and 2610.03797 (WAMJET) shares no coauthor with the Le Chen papers 2608.31057, 2609.32256, 2607.15388, 2608.25124 and 2608.06791, which share coauthors with each other. Confirm these are the same person before grouping them.

## Mechanism notes for the starred ids (from the abstracts)

**2603.28052 Meta-Harness.** An outer loop searches over harness code. Its proposer is an agent that reads the source code, scores and execution traces of every prior candidate through a filesystem, on the argument that existing text optimizers compress feedback too much. Abstract numbers: +7.7 points over a state-of-the-art context management system on online text classification with 4x fewer context tokens; +4.7 points on average across five held-out models on 200 IMO-level problems; beats the best hand-engineered baselines on TerminalBench-2 (no figure given). Claimed 76.4% with Opus 4.6: not in abstract.

**2603.19461 Hyperagents (DGM-H).** A hyperagent puts the task agent and the meta agent in one editable program, so the procedure that makes modifications can itself be modified. DGM-H extends the Darwin Gödel Machine this way and drops the assumption that task skill and self-modification skill line up, which only held for coding. The abstract reports improvement over time across diverse domains, wins over baselines without self-improvement or open-ended exploration, and meta-level improvements (persistent memory, performance tracking) that transfer across domains and accumulate across runs. It states no numbers. Claimed imp@50: not in abstract.

**2505.22954 Darwin Gödel Machine.** The system rewrites its own code and validates each change empirically on coding benchmarks instead of proving it beneficial. It keeps an archive of agents, samples one, and has a foundation model produce a new variant, which grows a tree of diverse agents. Abstract numbers: SWE-bench 20.0% -> 50.0%, Polyglot 14.2% -> 30.7%. Both claimed pairs are supported.

**2510.21614 Huxley-Gödel Machine.** The paper identifies a mismatch between an agent's benchmark score and its potential to produce better descendants (metaproductivity). It defines CMP, a clade-level metric that aggregates the benchmark performance of an agent's descendants, and HGM estimates CMP to guide the search over the tree of self-modifications. The abstract reports that HGM beats prior self-improving methods on SWE-bench Verified and Polyglot with fewer CPU hours, and that an agent optimized with GPT-5-mini and evaluated on SWE-bench Lite with GPT-5 matches the best officially checked human-engineered agents. No percentages are given.

**2511.13646 Live-SWE-agent.** The agent starts from a minimal bash-only scaffold (mini-SWE-agent) and evolves its own scaffold at runtime while solving the issue, with no offline training phase. Abstract numbers: 77.4% on SWE-bench Verified without test-time scaling, and 45.8% on SWE-Bench Pro. The claimed 77.4% is supported.

**2507.19457 GEPA.** A prompt optimizer that samples trajectories, reflects on them in natural language to diagnose problems, proposes and tests prompt updates, and combines complementary lessons from the Pareto frontier of its own attempts. Abstract numbers: beats GRPO by 6% on average and up to 20% across six tasks with up to 35x fewer rollouts; beats MIPROv2 by over 10% (for example +12% on AIME-2025). "Per instance" is not in the abstract.

**2610.22791 Self-HPO.** The framework alternates two steps. In the H-step the current policy analyzes its own failures and proposes harness candidates; in the P-step the policy is updated with reinforcement learning under the selected harness, and the hard tasks found in training become the next harness search set. Abstract numbers: Qwen3.5-35B-A3B average resolve rate 57.8% -> 64.8% across three coding benchmarks, with the joint gain exceeding the sum of the individual gains, and a further boost with a stronger external proposer (Opus 4.8). Claimed 61.0% -> 69.5%: not in abstract.

**2609.14857 ModularRSI.** Harness evolution runs on tasks disjoint from the evaluation benchmarks (2,000 curated executable tasks). It contrasts successful and failed trajectories of the same task and aggregates across tasks to find recurring deficiencies. The harness is split into five modules (Agent Loop, Tool Use, Observation Management, Context Management, Task Completion Detection) that evolve independently and are then integrated. The abstract reports consistent gains on TB2.0 and SWE-Bench Verified and transfer across foundation models, with no percentages.

**2605.30621 Harness Updating Is Not Harness Benefit.** The paper separates two abilities: producing useful persistent harness updates from execution evidence, and benefiting from an updated harness while solving tasks. Finding one: updating ability is flat in base capability, so even Qwen3.5-9B's updates give gains comparable to Claude Opus 4.6's. Finding two: benefit is non-monotonic, with weak models gaining little (they fail to activate or to follow harness artifacts), mid-tier models gaining most, and strong models gaining less than mid-tier. The abstract gives no numeric scores.

**2611.33519 PRECEPT.** An evolving library starts from authoritative secure coding principles and revises them against the agent's own security failures; a revision is kept only if fresh executions show more secure code with functional success within a small tolerance. Abstract numbers: agents fixed a vulnerability 85.7% of the time when shown the failing test, then reintroduced the same class in a new session 26.7% of the time (27.5% for agents that never saw it), across 14 task sequences. On unseen task families PRECEPT's weakest agent reaches 97.1% secure working code, against 81.9% for the strongest unaided agent and 87.7% for the strongest baseline. "Rules delivered at edit time": not in abstract.

**2611.37168 What Improves, Who Drives It.** A survey. It proposes a two-axis taxonomy (what improves, and who drives the improvement) and organizes prior work into seven milestones from output refinement through harness evolution to recursive self-improvement, then reviews benchmarks, applications and open problems. The abstract contains no numbers and no metric names. Claimed imp@k: not in abstract.

**2610.09239 The Winner's Curse in LLM Self-Improvement Loops.** The keep-if-better step is treated as selection under measurement noise, with a model of correlated candidate errors, tested on Qwen models rewriting their own instructions with 600 held-out items. Abstract numbers: in a pre-registered study, greedy loops' final selection-set score exceeded held-out accuracy by 13 to 20 points with 16 selection items and by 1 to 5 points with 256. Scoring the starting and current instruction on 64 never-selected items removes the average bias, but single estimates stay off by about 6 points; the tested acceptance rules did not beat greedy over whole runs. The claimed 13 to 20 points at n=16 is supported.

**2607.14004 Do Agent Optimizers Compound?** A two-phase continual-learning evaluation on hard Terminal-Bench 2.0 tasks compares GEPA, Meta Harness and RELAI-VCL at equal budgets. All three help in the static setting; once new tasks arrive GEPA transfers below the unoptimized baseline, Meta Harness transfers but does not improve further, and RELAI-VCL does both. Abstract numbers: lifelong average pass rate 76.4% for RELAI-VCL, 66.0% for GEPA, 64.6% for Meta Harness, 58.7% for the baseline. The stated cause is regression control built into the optimization loop.

**2609.36043 SAGE.** A replacement for the naive accept-if-average-improves gate. It compares the current and edited skill on identical validation items so that regressions are visible and penalized asymmetrically, and commits an edit only when a one-sided paired test finds its wins reliable against its losses. Abstract numbers: across five benchmarks and four backbones, lower regression rate in 19 of 20 settings (for example 36.5% -> 0% on LiveMath and 42.8% -> 0% on OfficeQA with DeepSeek-V4), highest final score in all 20, LiveMath 34.15 -> 48.78.

**2607.24300 Self-Authored Verification Is Unreliable (SEAL).** When an agent writes both its policy and its tests, self-assigned scores can stay near perfect while deployment performance falls. SEAL keeps the self-authored tests but adds a fixed harness-side audit the agent cannot author or inspect; the agent gets only accept or reject, and the incumbent is kept after a clear regression. The abstract reports that weaker agents damage earlier strategies behind easy self-tests, stronger ones mismeasure the deployment distribution, and SEAL beats unprotected baselines across six models and three seeds. No percentages are given.

**2608.31057 Measure Before You Manage.** A study of working memory in coding agents over 55 archived trajectories, finding that semantically different memory objects (instructions, artifacts, tool outputs, agent state) retain and compress differently. It evaluates an object-aware compression policy and a retrieval-based policy and finds that calibration gains may not transfer to held-out tasks and that equal token budgets do not mean equal delivered context or management cost. It proposes four evaluation levels: stored state, delivered context, management work, and task or process outcome. The only number in the abstract is 55.

**2607.15388 Precise but Uncoupled.** On 4,181 verifier-grounded Omni-MATH problems with matched gpt-oss-120b actors, broadcast-style peer discussion beats a planner-executor-reviewer pipeline from difficulty tier 4 upward. The pipeline's reviewer is more precise (0.861 vs 0.644), yet its useful critiques are much less likely to change the next candidate, so detection quality and critique uptake are separable. Forcing explicit acknowledgment lowers accuracy; embedding reviewer guidance in the solver's working context helps partly.
