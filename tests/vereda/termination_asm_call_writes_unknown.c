// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// A routine outside the program may write through what it is given, as a
// bodyless function may. The walker keeps memory across an asm that does not
// say it writes memory, so this one is refused (#1388).
int main(void) {
  unsigned n = 1;
  __asm__ __volatile__("call poke_outside" : : "a"(&n));
  for (unsigned i = 0; i < n; i++)
    ;
  return 0;
}
