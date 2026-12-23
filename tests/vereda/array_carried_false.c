// RUN: -m32 --property unreach-call --unwind 1
// RUN: -m64 --property unreach-call --unwind 1
// EXPECT: Summarised 2 array loop
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static unsigned values[256];
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 256)
    return 0;
  values[0] = 5;
  for (int i = 1; i < n; ++i)
    values[i] = values[i - 1] + 4 * i;
  for (int i = 0; i < n; ++i)
    if (values[i] != 5u + (i == 97) + 2u * i * (i + 1))
      reach_error();
}
