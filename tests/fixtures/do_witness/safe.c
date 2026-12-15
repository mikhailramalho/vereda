// Symbolic initialization keeps LLVM's entry phi and salvaged body update.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint() & ~1u;
  do {
    x += 2;
  } while (x < 20);
  if (x % 2u) reach_error();
  return 0;
}
