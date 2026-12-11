+++
schema_version = 1
id = "compact-027"
key = "eliminate-xor-linked-lists"
area = "compact"
status = "done"
complexity = "advanced"
afk = true
priority = "high"
blocked_by = ["compact-021"]
+++
# Eliminate remaining XOR-linked lists across Gecode

## Outcome

The compact-domain work leaves no predecessor/successor XOR-linked-list representation anywhere in Gecode production or generated source.

## Context

The old IntVarImp RangeList stored predecessor XOR successor in one pointer; the compact pair buffer has removed that implementation from this branch. A preliminary search found no second clear instance: the generic Gecode::RangeList in gecode/kernel/range-list.hpp is singly linked, while Int::ViewValGraph::CombPtrFlag XOR-encodes two graph endpoints and a flag but is not itself a linked list. Audit the complete tracked implementation and generator surface rather than treating that preliminary result as proof. This task extends the area-wide guarantee beyond IntVarImp while retaining the compact brief's copying/recomputation and Gecode Space-memory rules.

## Boundaries

- Define an XOR-linked list narrowly as a link field that stores predecessor XOR successor and requires the adjacent pointer to traverse in either direction. Distinguish boolean XOR, tagged pointers, hash/checksum XOR, endpoint-pair encoding, ordinary doubly linked lists, and the generic singly linked Gecode::RangeList.
- Inspect all Gecode production modules, public headers, checked-in generated sources, and the generators/templates that can recreate them. Classify each pointer-XOR candidate by owner, lifetime, traversal contract, allocation ownership, cloning or recomputation behavior, and consumers.
- If an actual remaining XOR-linked range list exists, replace it with purpose-built contiguous pair storage using the owning Gecode memory region and the compact area's canonical ordering, iterator, cloning, and failure-safety rules. Reuse the IntVarImp pair-buffer design where its invariants fit; do not introduce a general container or force range-pair storage onto unrelated graph data.
- If the audit finds more than one independent remaining owner/consumer family, split the implementation into explicit replacement tasks before editing those families. If it finds none, retain no speculative source change.
- Do not replace generic singly linked lists, ordinary graph links, or CombPtrFlag merely to remove the token XOR. Any broader pointer-encoding cleanup is separate work.
- Record a concise durable inventory and conclusion in the compact area; do not retain raw grep output, copied source, or temporary instrumentation.

## Done when

- [x] Every pointer-XOR candidate in current tracked production and generated source is classified, and the audit accounts for the old IntVarImp implementation on main as well as the current compact branch.
- [x] No actual predecessor/successor XOR-linked list remains in the completed branch; any discovered survivor is replaced or the task is split into bounded replacement work before implementation proceeds.
- [x] Any retained replacement preserves public semantics, traversal order, ownership, allocation-failure behavior, and independent cloning or recomputation, with no STL container or unrelated representation rewrite.
- [x] The compact brief records the area-wide guarantee and the distinction between removed XOR-linked storage and intentionally retained non-XOR or non-list structures.

## Validation

- Run deterministic tracked-source searches for pointer-to-integer XOR conversions, combined predecessor/successor accessors, and historical XOR-list signatures, then manually inspect every candidate and relevant generator/template.
- When no survivor is found, independently repeat the inventory from the completed branch and verify that generic RangeList and CombPtrFlag classifications are technically accurate.
- For any retained code replacement, run focused owner/consumer tests, forward/backward traversal and clone/recompute checks, applicable fault injection, and the repository's broader regression suite; add permanent tests only for a real public semantic gap.
- For a hot retained replacement, compare matched optimized code and representative runtime/allocation behavior against its immediate parent; a representation-wide regression must be investigated rather than averaged away.

## Result

Completed the area-wide tracked production, generated-source, and generator audit: the main-branch IntVarImp RangeList was the sole predecessor/successor XOR-linked list, and no survivor remains after its compact RangePair replacement.

Validation:

- Deterministic HEAD searches found no historical prevnext or GECODE_INT_RL2PD/PD2RL signatures and exactly one pointer/integer XOR family, Int::ViewValGraph::CombPtrFlag, which was manually confirmed as fixed graph-endpoint encoding rather than list linkage.
- Historical main inspection confirmed IntVarImp::RangeList required the adjacent node for forward/backward traversal and commit cb63df62b4 removed that owner and its XOR accessors.
- Manual inventory classified Gecode::RangeList/FreeList as successor-only, ViewValGraph::BiLink as ordinary doubly linked, pointer-tagging/state families as non-list encodings, and Boolean/hash/lexer/generated XOR as non-pointer logic or syntax.
- misc/genvarimp.py reproduced checked-in gecode/kernel/var-type.hpp and var-imp.hpp byte-for-byte from all four tracked .vis inputs.
- Independent verifier passed immutable snapshot Wc4728d7b9eee482f with no findings, and final snapshot comparison was equal.
