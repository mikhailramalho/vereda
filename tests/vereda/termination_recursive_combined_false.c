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
// RUN: -m32 --unwind 1 -DFORM=5 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=5 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$

extern unsigned int __VERIFIER_nondet_uint(void);

static unsigned long descend(unsigned long n) {
#if FORM == 1
  // The n>=1 edge does not dominate the call: n=0 may take the other path.
  if (n >= 1 || __VERIFIER_nondet_uint()) {
    if (n == 1)
      return 1;
    return descend(n - 2);
  }
  return 0;
#elif FORM == 2
  if (n < 1)
    return 0;
  if (n == 1)
    return 1;
  return descend(n);
#elif FORM == 3
  if (n < 1)
    return 0;
  if (n == 2)
    return 1;
  return descend(n + 2);
#elif FORM == 4
  // Facts about a narrowed argument are not facts about its whole value.
  if ((unsigned char)n == 0)
    return 0;
  if ((unsigned char)n == 2)
    return 1;
  return descend(n - 2);
#elif FORM == 5
  if (n > 0) {
    if (n == 1)
      return 1;
  }
  return descend(n - 2);
#else
  if (n < 1)
    return 0;
  if (n == 2)
    return 1;
  return descend(n - 2);
#endif
}

int main(void) {
#if FORM == 1 || FORM == 5
  return (int)descend(0);
#elif FORM == 2
  return (int)descend(2);
#else
  return (int)descend(1);
#endif
}
