# Pointer differences across objects (#2275)

Subtracting pointers into two objects is undefined (C17 6.5.6p9). Vereda
relies on that: `unobservedAddress` lets a C subtraction (clang's
`sub.ptr.sub`) pass without giving its objects a free place, so they keep the
gapped chain. Nothing checked it. Two adjacent `char[16]` locals `p` and `q`
with `if (q - p == 16 || p - q == 16) reach_error();` were SUCCESSFUL, while
a plain -O0 native build reaches the error at both widths. A loop on the same
condition was reported as terminating.

## Choice

A failing property at each subtraction, as the issue proposed, fits none of
the SV-COMP properties: valid-memsafety covers only valid-deref, valid-free
and valid-memtrack, and an unreach-call task is judged by `reach_error`
alone. It would turn an expected true into false.

Counting every subtraction that may cross objects as an observation is sound
and keeps every verdict of the sample below, but the static test cannot see
that a container's `end` and `begin`, both loaded, share a block. C++ tasks
paid for it: `deque_push_back_bug` went from 0.5 s to 4.4 s and from 1.5 to
11.4 billion instructions, `stack_size_bug` from 1.3 to 7.6 billion.

The walk knows more than the static test. Where it takes a subtraction it now
claims that both pointers have the same object. The claim is one of the
walk's admission obligations: if it can fail, no property is violated, but
the answer is UNKNOWN unless a real check fails, and an inductive step that
needs it is inconclusive. It mostly folds away: the pointers' objects are
known when the subtraction is walked. In an inductive step older blocks of
one allocation site share a tag, but their offsets are unconstrained there,
so their difference already takes every value.

Clang's name tells a pointer subtraction from an integer one, and the claim
uses the same test as the assumption. A subtraction that lost the name counts
as an observation, as does `(uintptr_t)p - (uintptr_t)q`, which is defined.
`leak_integer_distance_safe` subtracted pointers into two blocks; it now
subtracts the converted addresses, which is what it is about.

## Measurements

94 sv-benchmarks tasks whose code subtracts pointers (C++ containers,
coreutils, busybox, drivers, uthash, aws-c-common, string functions), with
60 s of CPU time each, under unreach-call or else valid-memsafety:
both builds answer the same 66, none wrong, with no verdict changed. No
answered task takes over 1.03 times main's instructions. CIL writes `skb_headroom` and
`ldv_ptr_err` in the older driver tasks as integer subtractions, which this
change does not touch.

Follow-up issues: none
