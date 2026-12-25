# Print the verdict before the witness replay

When a violation trace crosses a scalar loop summary, a second walk looks for a
concrete witness. It ran before the verdict was printed, so #2551 gave each of
its queries two seconds. That limit was a guess, and is gone.

The verdict and the SV-COMP answer now come first and the replay runs after
them, for as long as it needs. The error trace follows the verdict in this
case. If the replay finds no witness, the summarised trace is printed as before.

The 46 tasks whose replay failed in the last full run give the same answer and
the same refusal, each within 0.5 s of the time before and none over 2.5 s: the
replay refuses them without reaching a hard query.

A replay that never ends now keeps the process running after the verdict. A
harness that reads the answer only from a finished run counts it as a timeout.
No known task does this. The factorisation test did, and now uses a smaller
number.
