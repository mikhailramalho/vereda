# Object-size queries must not expose their pointer arguments

PR #447 bounds the printf model's string scan by the remaining size of its
source object. Its performance job reported `esbmc/32_floppy` regressing
from 27.61 to 81.40 seconds and 1022 to 1762 MB. This investigation merges
main `561d59d3`, including #419, before reproducing the regression.

## Root cause

The printf model declares `__vereda_object_size` as an ordinary external
function. LLVM therefore cannot infer that the source argument of the
model's `string` helper is non-capturing. Pointer capture analysis then
exposes three library globals: the `(nil)`, `(null)` and empty strings.
Exposed objects enter integer-address recovery and unknown-call memory
choices, increasing the symbolic formula even when the printf path is not
executed. Temporary logging confirmed that this bounded 32_floppy run
never executes the object-size call.

This is a static capture-analysis regression, not evidence that the added
string-bound guard itself takes a long time. The module has the same 34
globals in both cases, but the dumped formula declares 37 object bases
with #447 versus 34 with main's model. The three additional bases belong
to those library strings.

## Fix and its scope

The walker implements the intrinsic by returning object size minus pointer
offset. It stores no pointer, retains no provenance and exposes no absolute
address. The IR stage now marks the pointer parameter `captures(none)`
before running `cgscc(function-attrs)`, beside the existing annotation of
intercepted assertion failures. LLVM propagates the fact to the model's
string helper. No memory-purity attribute is added: capture behavior and
memory effects are separate contracts.

Marking the intrinsic centrally covers declarations from models and raw IR
without a Clang-specific attribute in each model. The printf model and its
bounded-string semantics remain unchanged. No solver options, renewal
policy or artificial training queries are changed.

## Controlled measurements

The verifier is RelWithDebInfo, built with GCC 15.2, LLVM 23.1.6 and the
same pinned camada 0.26 native solver libraries, with mimalloc 3.7.0. Models
are compiled by the LLVM 23 clang and opt using the normal CMake flags.
The model comparisons use copies of one verifier binary with alternate
model bitcode beside it; the fixed run adds only the IR annotation. Runs
are pinned to individual CPUs, under a 6 GiB address-space limit. All use
the same saved IR, compiled with division instrumentation disabled:

```
--unwind 1 --ub-pointer-check=false --ub-div-by-zero-check=false --error-label ERROR
```

| Configuration | Wall seconds | Peak RSS KiB |
| --- | ---: | ---: |
| Current main's model | 63.96 | 1051400 |
| #447's unmodified model | 189.88 | 1791248 |
| #447 plus the capture annotation | 62.06 | 1067504 |

All runs report the expected FAILED verdict. Two further paired runs,
using one annotated binary with the two model libraries and opposite run
orders on separate pinned CPUs, take 63.66 / 62.96 seconds for main's model
and 63.46 / 63.56 seconds for the fixed model. Across the three observations,
main's median is 63.66 seconds and the fixed PR's is 63.46 seconds. These
are local measurements on a shared host, not CI medians.

There is a structural check beyond timing: `--dump-smt-only` produces a
byte-for-byte identical standalone script with main's model and with the
fixed PR. Both are 1,853,918 bytes with 34 base declarations, SHA-256
`03916d0ec0b1d85fb1636025bf410f1ab9079fbd1713fd5193374d0284990037`.
The unmodified PR produces 1,930,120 bytes and 37 base declarations.

## Rejected experiments

Clamping precision to the object size once, rather than checking both
conditions in the loop, takes 190.08 seconds. Moving the bound check into
a guarded character-load helper takes 188.37 seconds. Both retain the
unannotated external call, so neither fixes the capture-analysis problem.
Neither rewrite is retained.

Clang's `noescape` parameter attribute is also insufficient: LLVM 23 emits
`captures(address)`, preventing retained provenance but still permitting
address exposure. The inferred string parameter has that attribute and
still exposes the objects; this experiment takes 174.46 seconds. The
intrinsic's actual implementation permits the stronger `captures(none)`
contract. No model declaration rewrite or diagnostic instrumentation is
retained.

## Verification and follow-ups

`object_size_nocapture.ll` checks the declaration and propagation to a
caller, while an unrelated external capturing call remains unannotated.
`object_size_hidden.ll` checks that querying a private object's size adds
no base declarations to an integer-address formula. Both tests fail with
the old binary. The existing #447 string-model tests also run on 32-bit
as well as 64-bit targets, covering narrow and wide strings and an offset
into an object.

The complete Vereda suite has 939 passes and one existing skip, with no
failures. The formatting/reallocation/object-size selection has 111 passes
and 37 existing skips, no failures; the original
`esbmc/sprintf_objsize_s_no_overflow` regression remains SUCCESSFUL.

Other internal helpers may need similarly precise capture contracts; audit
those individually rather than assigning memory purity or non-capture to
every builtin. The general learned-state questions from #452 remain, but
optimizing that state is not necessary to fix this regression.

Follow-up issues: #528 (audit other internal helpers), #452 (solver history).
