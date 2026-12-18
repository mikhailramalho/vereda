# Clearing thread-specific values without destructors

In #2192 a destructor reads a key with no callback. Keeping that value
throughout cleanup hid a failure when the runtime cleared the key first.
Always clearing it before the first callback would hide the opposite order.

For each pass keep the permutation of possible callbacks. Place each
plain key in a gap before, between or after those callbacks. Plain clears
in the same gap commute. An array indexed by generation gives repeated
writes the same position, including writes to a key whose creator is
walked later. A reassignment after the key's turn survives to the next
pass. One before its turn is cleared on this pass. If another pass runs,
finish the last gap before starting it.

A callback selected through a function pointer may resolve to null.
Clear its association at the scheduled turn independently of target
selection. Keep the original non-null write condition for checking
callbacks outside the cleanup snapshot.

## Verification

The previous #2190 build gave TRUE for the worker-published key, a worker
observing a cleared key on pass one, and a worker observing it on pass two.
The new build finds all three failures and proves the second-pass null
check. It also preserves a new value between a set and a get in the same
callback. All cases run at both pointer widths.

The main-only regression uses the deadlock option to enable the SC walker
on its own. The unreach-call run of that program also needs #2183 to select
the walker when no pthread_create occurs. A local build with #2183 at
`b700a3f2a` applied to this change returned FALSE_REACH on the original
program at both widths. Without that separate selection change, main-only
unreach-call still bypasses the walker.

Native ASan and UBSan runs at both widths aborted in the original program
and reached the error hook in the first-pass, second-pass, dynamically
null and worker-published cases. With the callback key allocated first,
glibc preserved the other value during that callback. Vereda explores both
relative orders, so the test requiring a stored value can fail in the model
even though that native order passes.
