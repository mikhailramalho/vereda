// RUN: --property-file %S/properties/termination.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// The program names outside, which may call forever, but no run reaches it.
extern void outside(void (*f)(void));

static void forever(void) {
  for (;;)
    ;
}

static int init(void) {
  int address = 0;
  return address ? 0 : -22;
}

int main(void) {
  int ready = init();
  for (int i = 0; ready == 0 && i < 10; ++i)
    outside(forever);
  return 0;
}
