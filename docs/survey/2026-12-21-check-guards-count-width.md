# Guarded walker checks and narrow zero counts

The walker can simplify a violation using learned path facts and the explicit
path guard, but the guard must remain outside the simplified expression: a
condition equivalent only on that path must not become an unconditional failure.
Keep the existing emission test before this simplification so an always-safe
check retains its property slot and later checks keep their identifiers.
Structurally zero-length helpers return before querying memory predicates or
building bounds. A length known zero only through path facts still takes the
normal emission test, so its retained check slots do not disappear.

The history matters here. #1006 retained a null predicate because memory used its
shape to choose a nullable pointer's live store destination. #1012 subsequently
made memory consult path facts itself and restored the dereference null fold.
This change preserves that current null-handling rule and exercises the original
nullable-store/bodyless-call regression. Other retained checks may simplify to
false violation terms without disappearing from the inventory.

For a width w, leading/trailing zero counts range from zero through w inclusive.
The ite chain therefore needs bit_width(w) bits, including the defined zero case.
Widen the completed count once. A poison-enabled zero still selects a fresh,
full-result-width value after widening; narrowing that value would constrain
poison incorrectly. Width one retains the existing Boolean conversion.

The C regression exercises generic fallback-zero builtins and traditional
clz/ctz on every one-bit input at widths 8, 16, 32 and 64. Traditional builtins
are never called with zero, which would be undefined C. Direct IR covers both
intrinsics and poison flags, including defined zero and highest-bit inputs.
Zero inputs are symbolic and constrained by verifier assumptions. Poison-zero
results are frozen and stored without asserting a particular refinement:
LLVM may legally choose one before encoding. A direct encoder unit test instead
checks each one-bit input, mixed-bit inputs, defined zero, and satisfiability of
zero, w and the full-width maximum as poison-zero results for every width and
intrinsic. Native C validation uses ASan and UBSan.


## Measurements

The change gains nothing measurable. On thirty of the slowest suite programs the
summed SMT dumps are 869,627,032 bytes before and 869,667,684 after, and dumping
takes 68.3 and 69.6 seconds; on a thirty-task SV-COMP sample (four with complete
dumps) the bytes are equal. The comparison binary predates this change's base by
several commits, so these numbers bound the effect rather than isolate it. No
verdict and no reported property id changed. Native validation of the new C
tests ran under ASan and UBSan.

Follow-up issues: none
