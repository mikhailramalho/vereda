// RUN: -m32 --k-induction --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An arbitrary pointer read from a loop-written slot can name even the
// private records array. The two direct field stores follow that write.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct record { unsigned value; unsigned char tag; };
static struct record records[256];
static unsigned a, b;
static unsigned *slots[2] = {&a, &b};
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned i = __VERIFIER_nondet_uint() & 7;
    unsigned *p = slots[i & 1];
    *p = 4;
    records[i].value = *p;
    records[i].tag = 2;
    if (records[i].value != 4 || records[i].tag != 2)
      reach_error();
    slots[i & 1] = __VERIFIER_nondet_uint() ? &a : &b;
  }
}
