// A per-cpu add (this_cpu_add) adds its value to the variable, so the count
// after adding 2 is not one more than before.
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int count;

int main(void) {
  int n = __VERIFIER_nondet_int();
  count = n;
  __asm__("addl %1, %%gs:%P0" : "+m"(count) : "ri"(2));
  __VERIFIER_assert(count == n + 1);
  return 0;
}
