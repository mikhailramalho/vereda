// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// A media callback taking a struct softc pointer can run a handler of that
// type, even when a handler of another struct pointer type is address-taken.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
struct device { int up; };
struct softc { int up; };
static int locked;
static void media_init(struct softc *sc) {
  if (sc && locked)
    reach_error();
}
void (*init_hook)(struct softc *) = media_init;
static void timeout(struct device *dev) {
  (void)dev;
}
void (*timeout_hook)(struct device *) = timeout;

int main(void) {
  init_hook(0); // keeps the handlers address-taken
  timeout_hook(0);
  struct softc sc;
  void (*init)(struct softc *) = (void (*)(struct softc *))__VERIFIER_nondet_pointer();
  locked = 1;
  init(&sc);
  locked = 0;
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)media_init; }
void reach_error(void) { __builtin_trap(); }
#endif
