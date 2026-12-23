# Limit the witness replay's solver time

When a violation trace crosses a scalar loop summary, a private walk at
bound two looks for a concrete witness. It runs before the verdict is
printed and its queries had no time limit, so a hard one could hide a
bug already found. Each query now has two seconds and the first unknown
ends the replay, which falls back to the verdict without a witness, as a
failed replay already did.

The new test asks the replay for a factorisation. On 5fea9a754 it gave no
answer in 45 s at either width. With the limit it reports the failure in
3.1 s at 32 bits and 5.3 s at 64 bits. The replay's walk is still
unlimited, but it runs at a fixed bound of two.

Follow-up issues: none.
