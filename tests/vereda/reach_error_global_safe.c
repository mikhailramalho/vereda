// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate @state in \[0,2\)
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$

// Deliberately omit noreturn, as in preprocessed benchmark declarations.
extern void __assert_fail(const char *, const char *, unsigned, const char *);

void reach_error(void) {
  __assert_fail("0", __FILE__, __LINE__, "reach_error");
}

extern unsigned __VERIFIER_nondet_uint(void);
static unsigned state;

static void count(void) {
  for (unsigned i = 0; i < 100 && __VERIFIER_nondet_uint(); ++i) {
    if (state == 1)
      state = 0;
    else
      ++state;
    // The quotient is 7 only for 21 through 23. Interval analysis alone
    // can still follow this arm to the error wrapper and its apparent return.
    if ((i == 80 && state > 1) || (i / 3u == 7u && i > 23u)) {
    ERROR:
      reach_error();
    }
  }
}

int main(void) {
  count();
}
