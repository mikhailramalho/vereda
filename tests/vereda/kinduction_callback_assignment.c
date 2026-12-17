// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
typedef void (*Callback)(unsigned *);
struct leaf { unsigned pad, *value; };
struct root { unsigned pad; struct leaf *next; };
static unsigned first, second;
static struct leaf a = {0, &first}, b = {0, &second};
static struct root x = {0, &a};

static __attribute__((noinline)) void forward(Callback call, struct root *p) {
  call(p->next->value);
}

int main(void) {
  Callback call = (Callback)__VERIFIER_nondet_pointer();
  volatile unsigned untouched = 7;
  while (__VERIFIER_nondet_uint()) {
    forward(call, &x);
    if (__VERIFIER_nondet_uint()) x.next = &b;
    if (untouched != 7) reach_error();
  }
}
