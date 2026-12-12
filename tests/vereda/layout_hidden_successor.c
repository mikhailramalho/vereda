// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
static unsigned char first, second;
static unsigned char *volatile saved;

void reach_error(void) { __builtin_abort(); }

int main(void) {
  __UINTPTR_TYPE__ base = (__UINTPTR_TYPE__)&first;
  saved = &second;
  // The byte at first fits here, but the next object cannot follow it.
  if (base == ~(__UINTPTR_TYPE__)0 - 1)
    reach_error();
}
