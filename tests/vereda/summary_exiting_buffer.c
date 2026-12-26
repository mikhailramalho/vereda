// RUN: -m32 --property valid-memsafety --incremental-bmc --max-k-step 1
// RUN: -m64 --property valid-memsafety --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The dereference check in this helper is part of every visit, including
// the one after the last back edge. For n == 1 only that visit runs.
extern unsigned __VERIFIER_nondet_uint(void);

static void fill(unsigned char *p, unsigned n) {
  do {
    *p++ = 1;
  } while (--n);
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (!n || n > 100000)
    return 0;
  unsigned char a[n];
  fill(a, n);
}
