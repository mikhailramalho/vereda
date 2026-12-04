// ESBMC takes null for one object and the addresses outside the program for
// another: ordering two null pointers, or two made from integers, is no
// same-object violation, ordering a null pointer against such an address is.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  FAILED +\[main\.same-object-violation\.1\]  line 13  Relational comparison
// EXPECT-NOT: line 1[12]  Relational comparison

int main(void) {
  char *n = 0, *m = 0, *a = (char *)0x10, *b = (char *)0x20;
  int r = n < m;
  r += a > b;
  r += n <= a;
  return r;
}
