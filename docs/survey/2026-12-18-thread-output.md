# Threaded character output and short writes

The standard stream checks and byte reads from #2155 also apply when a
program observes the result of `fwrite`. With either factor zero the result
is zero. Otherwise output can fail after any number of complete elements,
so the result ranges from zero through the requested element count. A
regression requests two elements and demonstrates a one-element write.

For `fputc` with an unused result, evaluating the character already accounts
for its reads. The existing stream check admits the stream operand and the
front end’s nonnull check on its loaded value.

In assertion-enabled builds a null argument to `pthread_create` previously
failed while tracing worker arguments. LLVM 23 gives constant data no use
list. These values cannot identify local storage and the walk skips them.
