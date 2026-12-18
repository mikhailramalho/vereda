// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// A timeout handler taking a struct device pointer cannot run through a media
// callback taking a struct softc pointer, though LLVM gives both one type.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
struct device { int up; };
struct softc { int up; };
static int locked;
static void media_init(struct softc *sc) {
  (void)sc;
}
void (*init_hook)(struct softc *) = media_init;
static void timeout(struct device *dev) {
  if (dev && locked)
    reach_error();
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
