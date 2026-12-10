// RUN: --property-file %S/properties/no-overflow.prp
// EXPECT: ^No overflow check is left after IR preparation$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// EXPECT-NOT: Walk time
// The loop guard i < length - 1 keeps i + 1 from overflowing, in every
// iteration and whatever the array holds. The ranges the branch conditions
// give the operands settle the check before any walk, where no bound
// unrolls the loop and the inductive step refuses the array handed to
// length_of (#1383, SV-COMP's array-memsafety/openbsd_cstrlen-alloca-1).
extern int __VERIFIER_nondet_int(void);
extern char __VERIFIER_nondet_char(void);

static unsigned length_of(const char *str) {
  const char *s;
  for (s = str; *s; ++s)
    ;
  return s - str;
}

int main(void) {
  int length = __VERIFIER_nondet_int();
  if (length < 1)
    length = 1;
  char *string = __builtin_alloca(length);
  for (int i = 0; i < length - 1; i++)
    string[i] = __VERIFIER_nondet_char();
  string[length - 1] = 0;
  return length_of(string) != 0;
}
