# Historical pointers in buffered formatting (#2060)

An induction header can represent several older allocations by one tag.
The walker used to stop at the entry to snprintf even when it could walk
the linked definition. The loader now marks every body validated by its
formatter traversal, including helpers reached from the va_list variants.
The walker can pass historical pointers through their argument bindings
and variadic slots. Calls with by-value copies and opaque effects still
need the ordinary coverage proof.

The C model reads a string through ordinary loads. A historical load gets
a fresh value, and the query for the remaining object size now gets a fresh
value too. Reusing one size could equate different generations. The model
writes output bytes and %n counts through ordinary stores. This preserves
concrete aliases while a later read through a historical tag still gets a
fresh value. Uncovered observations in helpers retain their own checks.

For integer output, a historical destination precludes using a single
object extent. A constant snprintf limit bounds the byte stores independently
of the destination. The count stores keep their own pointers and guards.
The inverse conversion cache must skip this case because reading back
summary bytes would treat them as one generation. When the limit cannot
bound the existing byte encoding, the walker enters the C model.

## Measurements

I compared cef239961 and this change with the unreach-call property,
k-induction and an explicit maximum of six on both 32-bit and 64-bit
targets. The results agreed across word sizes.

| Loop | Before | After |
| --- | --- | --- |
| Historical source, %.1s and %n | UNKNOWN | TRUE at 3 |
| Historical destination and count | UNKNOWN | TRUE at 1 |
| Alias observing both writes | FALSE | FALSE |
| Repeated copy and increment | FALSE | FALSE |

The opaque printf control still reports an uncovered historical allocation
at the first inductive step. The alias test observes both writes on the
fifth iteration. The copy test reaches the error only after the character
has advanced from a to e.

The original three Linux driver tasks used incremental BMC and k-induction
without an explicit maximum, with a 60 second limit and 4,000 MiB of address
space. All three used the invariant global load proof from #2071 in both
runs. They contribute no new verdicts here.

| Driver | Before | After |
| --- | --- | --- |
| 32_1 magellan | TRUE 0.71 s | TRUE 0.40 s |
| 43_1a magellan | TRUE 0.70 s | TRUE 0.40 s |
| 32_1 xtkbd | TRUE 0.61 s | TRUE 0.40 s |

Follow-up issues: none
