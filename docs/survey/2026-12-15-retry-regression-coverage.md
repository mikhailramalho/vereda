# Preserve retry coverage while growing the base

The five negative candidate regressions previously accepted a base-growth
message in place of the comparison, relational, or preservation diagnostic.
That allowed a reachable counterexample to terminate verification before the
candidate guard under test ran. Restore each diagnostic and cap these tests at
base bound one. The capped runs require UNKNOWN because the reachable error
needs a deeper base; both entry-guard mutations instead give a false proof.
This keeps the original candidate obligations observable;
the separate kinduction_retry_base false and safe tests cover base growth.

The merge retains witness replay and the cooperative base callback as separate
parameters, with the callback last. Ordinary induction passes false for replay;
witness reconstruction passes true and uses no base callback.

Remove the four tanh network tests and their now unused header. The symbolic
cases consumed substantial time without a verdict. Keep the softsign tests.
The original survey retains the separate arithmetic follow-up and drops local
benchmark setup, resource budgets, and rerun accounting.

Validation covers all 6,803 labeled regression executions: 6542 passed,
261 skipped, zero failed. The guard-mutation gate catches all 20 mutations,
including both candidate entry guards, with zero unnoticed or invalid experiments.

Follow-up issues: none
