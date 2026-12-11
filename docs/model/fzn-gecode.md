# Running FlatZinc with fzn-gecode

`fzn-gecode` solves a FlatZinc instance. It records the instance as a Model,
compiles it, and searches the compiled model, so the compilation levels and
passes of the [Model tutorial](README.md#levels-and-passes) apply to
FlatZinc as well.

```sh
fzn-gecode [options] model.fzn
```

A file name of `-` reads the instance from standard input. `fzn-gecode -help`
lists every option. The search and output options, such as `-a`, `-n`, `-p`,
`-t`, `-r`, `-restart` and `-s`, are described there; this page covers the
options that control the Model compilation.

## Model options

| Option | Effect |
| --- | --- |
| `-model-optimization O0..O3` | Compilation level; `O1` by default |
| `-model-enable-passes a,b` | Enable built-in passes by name |
| `-model-disable-passes a,b` | Disable built-in passes by name |
| `-model-distinct-clique-min-size n` | Smallest clique that `distinct-clique` replaces; 3 by default, at least 2 |
| `-model-pipeline` | Print the selected passes before the solutions |

Options can also be written with two dashes, as in `--model-pipeline`. The
pass names are those listed in
[Where a pass runs](passes.md#where-a-pass-runs), and the rules for enabling
and disabling them are those of
[Choosing a level](README.md#choosing-a-level).

`-model-pipeline` prints one comment line. It starts with
`%%%mzn-model-pipeline:`, followed by the level, the selected passes in
execution order, and the operation counts of the compiled model:

```text
$ fzn-gecode -model-optimization O2 -model-pipeline model.fzn
%%%mzn-model-pipeline: O2 graph-legalization ... normalization aliasing liveness cse lowering-preparation ...
```

The C++ driver options `-model-print` and `-model-dump-pass` are not
available, because FlatZinc output follows its own protocol.

## Errors

An unknown level, an unknown pass name, a mandatory pass in
`-model-disable-passes`, or a clique size below 2 makes `fzn-gecode` print a
message and exit with status 1 before it searches:

```text
$ fzn-gecode -model-enable-passes nosuch model.fzn
Error: Model FlatZinc options: Model::compile: unknown built-in pass 'nosuch'
```

## MiniZinc

The solver configuration that Gecode installs for MiniZinc lists the search
options of `fzn-gecode`, but not the Model options above. To use them, run
`fzn-gecode` directly on a FlatZinc file.

## FlatZinc operations in C++

Operations that exist only for FlatZinc and MiniZinc spellings, such as
one-based graph constraints, `regular` and `regular_nfa` with transition
tables, `seq_precede_chain`, `var_perm_sym` and `var_sqr_sym`, are declared in
`gecode/model/flatzinc.hh`, an internal header shared by Model and the
FlatZinc frontend that is not installed. C++ models use the general headers
instead: `extensional` with a `DFA`, `precede` with an array of values, and
lexicographic `rel`.
