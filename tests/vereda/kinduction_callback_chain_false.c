// RUN: -m64 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
typedef void (*Callback)(unsigned *);
struct leaf { unsigned pad, *value; };
struct root { unsigned pad; struct leaf *next; };
static unsigned first, second;
static struct leaf a = {0, &first}, b = {0, &second};
static struct root x = {0, &a}, y = {0, &b};

static __attribute__((noinline)) void forward(Callback call, struct root *p) {
  call(p->next->value);
}

int main(void) {
  Callback call = (Callback)__VERIFIER_nondet_pointer();
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    if (i == 0) forward(call, &x);
    if (i == 0) forward(call, &y);
    if (i++ == 3 && second) reach_error();
  }
}
