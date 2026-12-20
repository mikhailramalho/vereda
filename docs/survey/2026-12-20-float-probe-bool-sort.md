# Preserve Bool sorts in fixed numeric probes

The five reachability tasks aborted during the fixed numeric-input
probe added by `abbe3960fe96b6dd2a8604ae0e384da1836929ca` (#2274).
The driver enables this probe when the prepared module contains floating-point
nondeterminism and otherwise numeric inputs. This includes modules with
uninitialised-value stand-ins, even when the entry point is not a float kernel.

The nondeterministic-call handler constructed every fixed integer input with
`Terms::bv(0, width)`. LLVM i1 values use Bool throughout the encoder, whereas
`Terms::bv(0, 1)` intentionally denotes a one-bit bitvector. Returning that
bitvector for `__VERIFIER_nondet_bool` broke the encoder contract. Boolean
connectives and solver assumptions then received the wrong sort.

The handler now obtains the zero through `Encoder::value(ConstantInt::get(...))`.
That existing conversion produces Bool false for i1 and bitvector zero for
wider integer types. The correction is at the producer, so all downstream
consumers receive the correct sort. Converting all one-bit bitvectors to Bool
would be wrong: packed fields, extracted bits and floating-point encodings
legitimately use one-bit bitvectors.

A search of fixed-input handling and integer constant construction found no
second occurrence in the numeric probe. Cycle inputs already require i32;
ordinary nondeterministic inputs use the type-aware fresh-value encoder.
ConstantInt encoding already handles i1 correctly. The population-count and
count-leading/trailing-zero intrinsic paths also explicitly handle i1.

The reduced AWS-style regression combines floating-point nondeterminism with
`__VERIFIER_nondet_bool` and an error reachable when the Boolean is true and the
float is zero. Before the fix it aborts while asserting a bitvector as a
Boolean. After the fix the zero-input probe completes and the symbolic search
finds the error. Its native sanitizer build selects that error-reaching input
and aborts in `reach_error`, agreeing with the expected FALSE label.

Follow-up issues: none
