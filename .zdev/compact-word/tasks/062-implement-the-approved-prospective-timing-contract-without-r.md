+++
schema_version = 1
id = "compact-word-062"
key = "implement-timing-policy"
area = "compact-word"
status = "open"
complexity = "advanced"
afk = true
priority = "normal"
blocked_by = ["compact-word-061", "compact-word-059"]
+++
# Implement the approved prospective timing contract without rewriting history

## Outcome

The approved timing contract is executable and replayable with distinct old and new results and bounded collection behavior.

## Context

Read the accepted contract before editing. Start with task028/runtime.py and ancillary.py, task053/run.py and the quiet-rerun adapter, plus the new reconstruction entry point. Historical collectors feed stored decisions; modifying their defaults can invalidate replay. Prefer a small explicit prospective mode or local adapter that reuses stable machinery, preserving the historical behavior. The prior analysis must settle whether calibration uses native work rather than whole-process duration; implement the actual decision, not this example.

## Boundaries

- Only implement approved policy. Do not auto-relax the contract after failed samples or build a generic benchmarking framework.
- Keep original raw records and original summaries byte-for-byte unchanged; make the prospective contract explicit in new outputs.
- Do not import any candidate optimization into timing-tool changes.

## Done when

- [ ] Calibration, decisions, order balancing, uncertainty reporting and finite retries match every approved rule and use the correct work boundary for each probe.
- [ ] Results separately retain raw pair data, native/process durations, order, work/checksum, pass/fail/inconclusive/error/unsupported and admission outcome; a done pilot is not automatically usable.
- [ ] Collection stops at the approved work/time/session limit, handles interrupted/failed subprocesses and exposes incomplete coverage instead of silently retrying or passing.
- [ ] Old saved examples reproduce their old decisions through the historical path; prospective calculations reproduce the approved hand-worked examples, including sign reversal, effect near threshold, short native duration and unavailable data.
- [ ] Provide a dry-run or replay command showing the exact planned sessions and maximum collection budget without executing the workload.

## Validation

- Add only small deterministic numerical/contract regression cases where the changed logic needs protection; reuse existing script checks for invocation and row accounting.
- Run offline replay and dry-run; do not collect a performance campaign in this task.
- Review command-line/default compatibility and verify no historical files were rewritten.
