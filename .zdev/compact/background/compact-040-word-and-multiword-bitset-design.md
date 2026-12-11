# Compact-040 one-word result and multiword extension seam

## Result

Reject the one-word representation. Production and maintained tests remain
byte-identical to admitted HEAD
`6e3624eafef05467aa03428bdbfe5aab03b13355`. The candidate was built in a
fresh clean detached worktree from that revision. No candidate source or test
change entered production.

The semantic candidate used `_range_count == 0` for word, `== 1` for bounds,
and `>= 2` for external pairs. Its union contained either existing
pointer/capacity state or exactly one `std::uint64_t` plus signed `int` base.
`dom`, cached size, the 64-byte `IntVarImp`, and 16-byte public iterators were
preserved. Fixed-width IntVar-local helpers did not depend on `unsigned long`,
`Support::BitSetData::bpb`, or `Extensional::TinyBitSet`.

One range normalized to bounds; fragmented inclusive spans through 64 used
word; wider fragments used external pairs. Word tells stayed word or collapsed
to bounds. Spills allocated and populated replacement storage before publishing
it. Bounds and word cloned by value; external pairs cloned exact-live.

## Four measured cycles

Each cycle changed the clean current-source candidate, rebuilt without
instrumentation, and measured matched fixed work. Checksums matched.

### 1. Bounds and external dispatch

Word membership and regret moved from common full-domain code into out-of-line
cold helpers. Bounds and external header paths retained direct checks. Source
SHA-256 moved from semantic candidate
`698dd932…/bee61f6b…/1a7263a0…` to
`32eede24…/8bbed9c8…/05a78329…`; library SHA-256 was
`15567a6ec4c026d0ca15c9a0307a6c1c35fcc56e942e1dc6d65f1bff3f3a0013`.
Raw before/after SHA-256:
`564fa3a41efc4ea3eb8cc749a17a7b6e446f5292bb996f663e611288d3e23d0b`.

External query residual became +0.68% instructions at 64 ranges and +0.10% at
512; external clone became -0.16% and -0.19%. Bounds query remained +4.80%
against the semantic candidate. Final symbol inspection SHA-256
`a986e4b7985b9bd37948c48b3d13183d23fdd42ff88822016ed61d5317fdaec4`
shows distinct `in_word`, regret-word, and `in_full` symbols.

### 2. One-pass construction and spill

One `IntSetRanges` cursor accumulated the eligible word and at most 32
canonical prefix pairs. On the first range beyond span 64 it allocated once,
copied that bounded prefix, and streamed the current and remaining ranges once.
There was no wide pre-scan or whole-domain materialization. Source SHA-256
became `32eede24…/f5c69755…/05a78329…`; library SHA-256 was
`229789fe68d8373f3a97ce8065f907cac81da7f824b347fea3b4616b4ddae193`.
Raw SHA-256:
`a85c28c54241cdd8e98fe93c6c5e50eab5fa72593d2270b8fe20f09e3e35b4eb`.

External construction improved 31.36% instructions/26.36% wall at 64 ranges
and 34.86%/27.71% at 512 versus the preceding candidate. Eligible 16-run
construction still regressed 3.06% instructions, although wall improved 7.85%.
Against production, the finalist remained +246.25% instructions/+62.71% wall
for 16 runs, +259.45%/+43.32% for 64 external ranges, and
+516.13%/+106.37% for 512.

### 3. Word run cursor

Forward increment replaced a rescan with the low-bit carry identity to clear
the first run; backward increment retained its endpoint scan but cleared
directly below the run. Public iterator footprints stayed 16 bytes. Source
SHA-256 became `32eede24…/c4a84d82…/05a78329…`; library SHA-256 was
`7d91639208819b47d2d616c2b53e553a43ccb03747a7fe1d416486498bcfd1dd`.
Raw SHA-256:
`b580817aaa82ce96ee3259e11b8d0406319287b360f9890a7dea3695f70ae6f1`.

The 16-run aggregate improved 5.75% instructions and 38.79% wall versus the
preceding cursor, but remained +264.48% instructions/+200.44% wall versus
production. It did not repair the required short-iteration XOR control.

### 4. Dependent external inter/minus isolation

A dedicated known-external pair iterator replaced the word-capable public
iterator only at dependent external `inter`/`minus` entry. Bounds retained the
public iterator; word retained its direct mask and local old-domain snapshot.
An initial external-only measurement exposed that bounds must not enter the
known-external iterator. Focused testing found that fault, the entry was split,
and the corrected finalist rebuilt cleanly. Final source SHA-256 was
`36d507f3…/8f5ac528…/05a78329…`; final library SHA-256 was
`02ad0662b5281263c5910381c0cb2c49f04d0e1e674c85ee214acf1007be488e`.
Cycle raw SHA-256:
`245cde340f1bdcb6f20e725bf05716fc030354766f26ad4645c195f85936627e`.

Dependent external range intersection improved 31.30% instructions at 64
ranges and 34.20% at 512; range subtraction improved 17.93% and 20.23%.
Corrected finalist versus production residuals were at most +1.20%
instructions/+0.71% wall for dependent external range inter/minus.

## Final decision

Final five-pair raw SHA-256:
`e736089ec03a0e71ce6d58aa6d09647528f9a83d289ab4f2f1a9474898e08d63`;
summary SHA-256:
`14309e15f09acc39a84f88437af7f1b53897f93f92c6f4eaa99976e281135f22`.
The candidate won word clone (-32.24%) and iterator inter/minus families
(-30% to -81%), but failed required controls: 16-run construction +246.25%,
16-run iteration +264.48%, bounds query +12.01%, external clone-first
+12.19%/+19.63%, and external construction +259%/+516%. It therefore failed
both the XOR repair and unchanged-path retention rules.

It was not eligible for the full A15/B1 sequence. A fresh three-pair model
rejection check (raw SHA-256
`f6d4b70a3e4a981f0c13b1bc80ac252b258ad0deb4a03e93dd314fc1cbd26391`)
gave Alpha candidate/current instruction ratios 0.9801, 0.9901, and 1.0201 at
1/1, 8/2, and 32/33. Reified black-hole ratios were 1.1371, 1.1689, and
1.1453. Search tuples and solution content matched. Every black-hole row
exceeded 1.05.

### Qualified current/final/XOR controls

The decision rows were rerun for nine alternating process pairs against current
compact, corrected final, and pinned XOR revision
`802ef9eb3f9047dab50c9960079e0ceb69ded227`. Raw SHA-256 was
`86a1c2a417faae5abb62ede043ad38eca465d066ddc764f5cfc43c0a14112df9`;
summary SHA-256 was
`ebcc910385fd853bf91b803fbf7fe0a2e523ffc8a378eeb9acf021154304cb7a`.
Current/final/XOR harness SHA-256 identities were respectively
`fc1ee5eb0db1e54584806d1285c2cc79439762edc1b492a284444a70431b84f2`,
`8da8ceea831f7f0a9fed9505a38c5bf8638d77d95620dd10e3884a0709c28b7c`,
and `8d283d4d78b2d40d504271310d2a299a1e995d2f5d9d49282bf2fe1cf6eca437`.
The command was `/private/tmp/compact040-qualified-fixed.sh`; its SHA-256 was
`1bc555781a032a0b4a41a349be33bf8975d0a577c2482f42a481f5604e970ebb`.

The 9-pair rules produce credible rejection without extension: one-range
construction was 1.0572x current wall with 8/9 candidate-slower pairs and
0.17% candidate CV; 16-run construction was 1.6269x with 9/9 and 0.39% CV;
16-run iteration was 3.0024x with 9/9 and 0.68% CV. Two- and eight-run rows
were included. The apparent two/eight construction wins did not offset the
required 16-run or boundary failures. Split-collapse was 1.0212x current but
1.1032x XOR; 16-run front deletion was 1.1666x current and 1.2638x XOR.
Thus no current XOR short-iteration, first-split, or front-movement failure was
repaired. The clearly directional, stable failures are not near-boundary rows
and require neither a 15-pair extension nor a separate boundary repeat.

The fixed and iterator harnesses together exercised construction, clone,
clone-first-update, size/membership/median/regret queries, forward range/value
iteration, scalar split/front/drop tells, and all six range/value iterator tells
with both dependency settings. Shapes 1, 2, 8, 16, 64, and 512 were covered.
The differential corpus supplies backward range/value ordering, individual
`lq/gq/eq/nq`, signed/limit arithmetic, spans 1/63/64/65, self-derived aliases,
exact deltas, and conversion directions. Those semantic boundary cases were
not used to overrule the qualified fixed-work rejection.

Focused optimized Int::Basic and Int::Dom passed after the corrected entry
split; output SHA-256:
`1702bf5f835a8e1ed836628f2a0a56b949ccde4a8b2e4dc9035f33b17d799c8b`.
The compact-037 differential corpus was rebuilt against current and the
corrected finalist; outputs compared byte-identical. Final output SHA-256:
`83b32978f89a2af4bd693a15116b24de3fdff8bcc339b8d31c80f9e4bcc55936`.
The same corpus passed an assertion-enabled Debug build and an ASan+UBSan build
with `detect_leaks=0`, `halt_on_error=1`; both produced the same output digest.
Assertion executable SHA-256 was
`59cc6c3c11ebdfba17eb0e296c6611b91a9b7a6830718e5e51d190420e996967`;
sanitizer executable SHA-256 was
`37b7d0906110ddcda2e5a44ecff6415a7c5953e4580d4a3ef35ea61660ba2af2`.

The unchanged official PairBuffer test correctly fails against word semantics
because it expects the formerly sparse small construction to allocate. A
disposable word-aware fault overlay (SHA-256
`6c45f59eeb7114894719de5ad15429e7919301e4951a41d7f28896d0964b9763`)
proved that word construction/clone/tells leave the pair failpoint armed,
word-to-external publication is failure-atomic, and external clone/growth still
consume it. Its output SHA-256 was
`64f48211b002db402a14367478d4e212144ac32b57ac8923a7fa32b525a5bfe9`;
AdvisorCopy, PropagatorCopy, BrancherCopy, and PairBuffer all passed.

AppleClang 21.0.0 on Darwin 25.6.0 arm64 was the only available compiler/CPU
target. The current and finalist layout probe compared byte-identical (SHA-256
`bf6c362fbb8110ae062ce51d319682d223aa6c6aa68144d49f5fa55e4e5f4fe5`):
`IntVarImp` 64/8, `IntVarImpFwd` 16/8, `IntVarImpBwd` 16/8,
`IntVarRanges` 16/8, and `IntVarValues` 24/8. The union declaration and compile
type checks used `std::uint64_t`; storage is exactly eight bytes and independent
of `unsigned long` and `Support::BitSetData::bpb`.

Production byte identities at rejection:

- `gecode/int/var-imp.hpp`: `61efbe5dba8906e2bb092470682902781215e1e3d18e951e5d5cef62540314cf`
- `gecode/int/var-imp/int.hpp`: `b87b35740c5441f5b39361a9f0f4be77e63cde54cce66adfde312a721fb70af8`
- `gecode/int/var-imp/int.cpp`: `20922ef67bcd84c5dccb68c5fea70a6ebd8251967525cde1a1cdb634ec4eeeee`
- `test/int/basic.cpp`: `f11524f0c6c048dbb3b9f8b683d7f3997b91dfad0d091a76f587fb912f95f520`
- `test/fault.cpp`: `af908c3b7ecee67ce978779f55d623d7c62b670a15b281ed32d0d6aae6357205`

## Deferred multiword cost model

Multiword storage can reuse the discriminator/base/helper seam, but cannot
simply replace `_bits` with a pointer:

- More than one word needs Space-owned storage and an exact allocation count;
  the one-word case must remain inline.
- Clone requires exact-live allocation/copy and partial-clone recovery; storage
  must never be shared between Spaces.
- Endpoints and ordered runs must skip empty/full words and join cross-word
  runs. A pointer plus one cursor word exhausts the 16-byte iterator budget.
- Bounds/word/multiword/external conversion needs a non-oscillating policy.
  Allocation and complete population precede publication; external conversion
  requires measured benefit, not span eligibility alone.
- Storage and arithmetic remain explicitly 64-bit. `Support::BitSetData` is
  algorithmic prior art, not representation, because its width varies.
- Every out-of-object word array belongs to its Space and is freed with its
  exact allocation count; failpoints must observe unchanged old state.

This task neither prototypes nor accepts/rejects multiword storage. A future
attempt first needs production-equivalent bounds construction/query code and
amortized word-run scans within the existing public iterator footprint.
