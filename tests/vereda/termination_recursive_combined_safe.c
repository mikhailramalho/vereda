// RUN: -m32 --unwind 1 -DFORM=0 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=0 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=1 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=2 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=2 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=3 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=3 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=4 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^Argument descent bounds recursion and every remaining loop is finite$
// EXPECT-NOT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$

#if FORM == 2
typedef long rank_t;
extern long __VERIFIER_nondet_long(void);
#define input __VERIFIER_nondet_long
#else
typedef unsigned long rank_t;
extern unsigned long __VERIFIER_nondet_ulong(void);
#define input __VERIFIER_nondet_ulong
#endif

#if FORM == 4
static rank_t descend(rank_t n);
static rank_t forward(rank_t n) {
  if (n < 1)
    return 0;
  if (n == 1)
    return 1;
  return descend(n);
}
#endif

static rank_t descend(rank_t n) {
#if FORM == 1
  if (1 > n)
    return 0;
  if (1 == n)
    return 1;
#elif FORM == 3
  if (n < 3)
    return 0;
  if (n == 3)
    return 1;
  if (n == 4)
    return 2;
#else
  if (n < 1)
    return 0;
  if (n == 1)
    return 1;
#endif
#if FORM == 3
  return descend(n - 1) + descend(n - 5);
#elif FORM == 4
  return forward(n - 2);
#else
  return descend(n - 1) + descend(n - 2);
#endif
}

int main(void) { return (int)descend(input()); }
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
