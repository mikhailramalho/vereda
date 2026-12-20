// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --ub-pointer-check=false --property-file %S/properties/unreach-call.prp
// RUN: -m64 --ub-pointer-check=false --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A filtered or disabled relation check cannot restrict observable ordering.
int a, b, c;
void reach_error(void) { __builtin_abort(); }
int main(void) {
  if (&c < &b && &b < &a) reach_error();
  return 0;
}
