// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: call to poke_outside from inline assembly at .*, which may call a function whose address is taken$
// A routine outside the program may call a function whose address the
// program takes, as a bodyless function may (#1388).
static int spin(void) {
  for (;;)
    ;
}

int (*handler)(void) = spin;

int main(void) {
  __asm__ __volatile__("call poke_outside" : : "a"(&handler) : "memory");
  return 0;
}
