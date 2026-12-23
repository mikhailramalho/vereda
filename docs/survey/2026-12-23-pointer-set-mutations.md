# Separate the two pointer-set obligations

The candidate arrival cache changed the signature of holds. Updating
the two mutation anchors restored manifest validation, but the old
callee test still reached its failure with either mutation. It remains
in the regression suite.

Use an address of a local outside the proposed set of global addresses.
For initiation the local is the initial value and the loop can keep it.
For preservation the loop starts at a global and can switch to the local.
The check waits until iteration five, so a false proof at an earlier
bound is visible.

At both pointer widths both tests reported FAILED on the unmodified
walker. The respective mutation changed each to SUCCESSFUL. Disabling
initiation alone left the preservation test FAILED. Both manifest rows
now require the negative baseline and a false proof on every run.

Follow-up issues: none
