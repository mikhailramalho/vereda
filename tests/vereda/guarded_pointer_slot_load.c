// RUN: -m64 --incremental-bmc --property-file %S/properties/unreach-call.prp
// RUN: -m32 --incremental-bmc --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer load under a deep guard can prove keep with a warm entailment
// cache and miss it after visiting other slots. Only even slots and the
// initial slot are reachable under the assumption.
extern _Bool __VERIFIER_nondet_bool(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
#define D2(m) m m
#define D4(m) D2(m) D2(m)
#define D8(m) D4(m) D4(m)
#define D16(m) D8(m) D8(m)
#define D32(m) D16(m) D16(m)
#define D64(m) D32(m) D32(m)
#define D128(m) D64(m) D64(m)
#define D256(m) D128(m) D128(m)
#define GUARD & __VERIFIER_nondet_bool()
#define SLOT \
  p = __VERIFIER_nondet_bool() ? p : &slots[i]; ++i; \
  p = keep ? p : &slots[i]; ++i;
#define EXTEND right = extend(right);

static _Bool extend(_Bool x) { return x & __VERIFIER_nondet_bool(); }
static int target, other, *slots[257];

int main(void) {
  _Bool keep = __VERIFIER_nondet_bool();
  int i = 0;
  int **p = &slots[256];
  D128(SLOT)

  _Bool left = __VERIFIER_nondet_bool() D256(GUARD) D128(GUARD);
  _Bool right = keep;
  D256(EXTEND)
  __VERIFIER_assume(left & right);

  slots[255] = &other;
  slots[256] = &target;
  int *value = *p;
  if (value && value != &target)
    reach_error();
}
