// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 3 --no-scalar-reachability
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 3 --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// A captured callee local is concrete during its call. Earlier calls leave
// dead summary identities, not aliases of this activation's local.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct record { int value; };
struct record *saved;
__attribute__((noinline)) void publish(void) {
  struct record local;
  local.value = 7;
  saved = &local;
  if (saved->value != 7)
    reach_error();
}
int main(void) {
  while (__VERIFIER_nondet_uint())
    publish();
  return 0;
}
