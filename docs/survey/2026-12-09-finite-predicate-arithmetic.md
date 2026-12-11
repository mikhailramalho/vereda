# Concrete arithmetic in finite scalar-state predicates

Part of #1066. Explicit-state search previously refused arithmetic even when
only a predicate used its result. It now evaluates concrete Add/Sub operations
without poison flags using the prepared IR bit width and wrapping semantics.

This path requires one integer header PHI and no global snapshot objects.
Every initial and next value must come from literal constants, PHI/select
value arms or identity reuse of the old PHI. Their union is a finite domain;
every snapshot is checked against it. Arithmetic or input-dependent state
updates decline the proof, rather than starting an expanding search. No
state-count heuristic or time budget is introduced.

The input alphabet and its other-values class are unchanged: that abstract
class cannot enter arithmetic. Helpers, unknown/malformed calls and module
startup code also disable this additional path. Existing bitwise search is
unchanged. Division, multiplication and shifts remain unsupported.

Four 32/64-bit configurations change from UNKNOWN to a two-state proof.
Reachable failures still fail through BMC, and expanding-state controls are
refused. Direct IR controls cover every PHI/select alternative, modular wrap,
poison/undef, exceptional unsupported operations and builtin/callback gates.
Native positive and false controls agree at both widths, with address and
undefined-behaviour sanitizers at 64 bits.

Validation: 49 focused tests, 3,721 own tests and 35 active input/state/switch
imports pass. Five existing own tests remain skipped.

General arithmetic state updates remain in #1066. The audit found the legacy
search can ignore module startup code; that separate bug is tracked in #1291
and is not fixed here. No corpus-answer or performance gain is claimed.
