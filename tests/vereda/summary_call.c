// A summarised array loop whose body calls defined functions exercises
// Walk::drive()'s stopLoop path: each call suspends and resumes within the
// single summarised iteration without advancing past the summarised loop.
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT-NOT: Unwinding loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

#define N 100000
int a[N];

__attribute__((noinline)) static int add_one(int v) { return v + 1; }
__attribute__((noinline)) static int compute(int i) { return add_one(3 * i); }

int main(void) {
  for (int i = 0; i < N; i++)
    a[i] = compute(i);
  unsigned x = __VERIFIER_nondet_uint();
  if (x < N)
    __VERIFIER_assert(a[x] == 3 * (int)x + 1);
  return 0;
}
