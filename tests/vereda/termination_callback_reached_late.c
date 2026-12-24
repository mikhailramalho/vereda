// RUN: --property-file %S/properties/termination.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: call to outside .*, which may call a function whose address is taken$
// EXPECT-NOT: ^TRUE$
// Only the third iteration, for one input, reaches the call.
extern void outside(void (*f)(void));
extern int __VERIFIER_nondet_int(void);

static void forever(void) {
  for (;;)
    ;
}

int main(void) {
  int input = __VERIFIER_nondet_int();
  for (int i = 0; i < 3; ++i)
    if (i == 2 && input == 7)
      outside(forever);
  return 0;
}
