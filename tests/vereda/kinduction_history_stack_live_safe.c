// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 3
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// The child's new local cannot overwrite the still-live caller local.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int *saved;
__attribute__((noinline)) void child(int *parent) {
  int local = 11;
  saved = &local;
  *saved = 12;
  if (*parent != 7 || local != 12)
    reach_error();
}
__attribute__((noinline)) void parent(void) {
  int local = 7;
  child(&local);
  if (local != 7)
    reach_error();
}
int main(void) {
  while (__VERIFIER_nondet_uint())
    parent();
  return 0;
}
