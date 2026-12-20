// RUN: -m32 --property-file %S/properties/unreach-call.prp --dump-smt-too
// RUN: -m64 --property-file %S/properties/unreach-call.prp --dump-smt-too
// EXPECT: \(declare-const \|base#2\|
// EXPECT: ^VERIFICATION FAILED$
static unsigned char first, second;
static unsigned char *volatile saved;

void reach_error(void) { __builtin_abort(); }

int main(void) {
  __UINTPTR_TYPE__ base = (__UINTPTR_TYPE__)&first;
  saved = &second;
  // Observing first's base publishes second's queued layout row (#1664); with
  // arbitrary ordinary order (#2216, #2228), second may precede first so
  // first may end where the last page, which no object enters, starts.
  if (base == ~(__UINTPTR_TYPE__)0 - 4096)
    reach_error();
}
