// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// On i386 the unsigned long prototypes produce plain calls. Each global
// slice must retain the provenance of its own pointer at exit.
extern void *malloc(unsigned long);
extern void *memcpy(void *, const void *, unsigned long);
extern void *memmove(void *, const void *, unsigned long);
static unsigned char buf[4096];
int main(void) {
  void *p = malloc(8);
  void *q = malloc(8);
  memcpy(buf + 8, &p, sizeof p);
  memmove(buf + 16, &q, sizeof q);
  return 0;
}
