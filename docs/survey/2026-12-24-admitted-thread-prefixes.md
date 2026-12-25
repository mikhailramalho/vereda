# Counterexamples on admitted thread prefixes

Nightly run 51510907550 lost two overflow reports and one race report when the SC walker rejected an alternative execution. At main 35d4ba21c, a single satisfiable admission failure discarded the entire threaded walk and retried only the part of main before the first spawn.

## Rule

Keep the existing per-obligation universal checks. If one returns SAT after the full SC ledger has been encoded, the driver can look for a violation among admitted prefixes. Keep the guards, clocks, read sources, object identities and checks of that same ledger. The per-instruction continuation guards already allow threads to stop before their next observation. Require the failing obligation and each remaining admission obligation to hold on the model used for reporting. The previous checks were UNSAT for invalidity on the unrestricted ledger and hence remain valid on its subset. These constraints are recorded through the term builder so renewing the solver replays them too.

Only an actual program violation may escape this search. Suppress successful sibling statuses, which cover only a subset of executions. A safe or unknown result, a cut, or no remaining program claim discards the restricted solver and leaves the independent pre-spawn fallback in place. A failure constructing the ledger or an inconclusive admission query also retains the old fallback. No extra speculative solver query is issued. Single-property reachability, overflow and race checks use this path. The change leaves memory properties, deadlock, induction candidates, dumps and multi-property reports alone.

## Measurements

Release build with LLVM 23.1.6 and Bitwuzla 0.11.1, ILP32, competition wrapper with incremental BMC and k-induction. All three gave UNKNOWN with the original walker. These are individual local measurements of verifier time while other work was running.

| Task | Verdict | k | Seconds |
| --- | --- | ---: | ---: |
| pthread-overflow/order-missing-join | FALSE_OVERFLOW | 1 | 0.16 |
| pthread-driver-races/char_pc8736x_gpio_pc8736x_gpio_get_pc8736x_gpio_set-set_ovfl | FALSE_OVERFLOW | 127 | 1.62 |
| pthread-race-challenges/per-thread-array-join-counter-race-2 | FALSE_DATARACE | 1 | 18.43 |

The first failure is the addition in main at line 50. The second is the shift in pc8736x_gpio_set at line 6860. The race witness names the worker at line 1073 and main at line 1122. The wrapper still lacks overflow violation witnesses.

All five new tests ran at both widths, also with fresh solvers. The overflow, race and reachability cases changed from UNKNOWN to FAILED. A race requiring an expired argument and an overflow after an unsupported store stayed UNKNOWN. The native harness selected the valid branch of the reachability test and exited with 42. UBSan independently reported the signed overflow with a live argument. The serial native harness cannot demonstrate a concurrent race.

Three existing race controls also changed from UNKNOWN to FALSE_DATARACE at both widths. The symbolic unlock can select the acquired mutex and release it before the first increment. The published local can be accessed by a second worker while the first worker is still alive. In the TLS choice both workers can select the same global. Each regression still excludes the static race proof.

Follow-up issues: none.
