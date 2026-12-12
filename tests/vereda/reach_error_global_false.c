// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$

extern void __assert_fail(const char *, const char *, unsigned, const char *)
    __attribute__((noreturn));

void reach_error(void) {
  __assert_fail("0", __FILE__, __LINE__, "reach_error");
}

static unsigned state;

// Only the failure arm stops. The store on the returning arm reaches count.
static void update(unsigned i) {
  if (i == 100)
    reach_error();
  if (i == 2)
    state = 3;
}

static void count(void) {
  for (unsigned i = 0; i < 100; ++i) {
    if (state == 1)
      state = 0;
    else
      ++state;
    update(i);
    if (state > 1) {
    ERROR:
      reach_error();
    }
  }
}

int main(void) {
  count();
}
