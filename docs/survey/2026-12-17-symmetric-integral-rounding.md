# Sharing integral rounding across negation

The [PR benchmark](https://github.com/mikhailramalho/vereda/actions/runs/50143035736/job/154628769505)
measured a wall time increase from 3.51 to 6.28 seconds on lib_lrint.
The deferred storage change removed eight assertions for unused initial
double values. The remaining assertion was unchanged, but Bitwuzla took
longer to solve it. Eagerly converting all input symbols restored the
old query and its time at the cost of reintroducing irrelevant assertions.

For nearest rounding (either tie rule) and rounding toward zero, rounding
a negated operand equals negating the rounded operand. This includes the
signs of zero and holds for native SMT floating point with its single NaN.
Use the latter form for a recorded negation so the solver can share the
rounded term. Directed rounding toward either infinity, dynamic rounding
and bit-vector encodings keep their existing forms. A symbolic miter
checks the identity on all values of a small native IEEE format.

The lib_lrint dump now contains two roundToIntegral expressions instead
of four. In three concurrent trials per version, median solve time was
11.38 seconds on 2b7401fe9, 18.26 seconds on 6636e8dc3 and 9.80 seconds
with the rewrite. All runs verified successfully. These are diagnostic
timings under contention.

Follow-up issues: none
