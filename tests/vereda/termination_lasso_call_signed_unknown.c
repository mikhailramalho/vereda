// RUN: -m32 --property termination --unwind 4
// RUN: -m64 --property termination --unwind 4
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The run never ends, but the callee's add carries nsw: a function main
// calls is audited as main is, and signed arithmetic stays refused (#1372).
int level;
static void rise(void) {
  if (level < 2)
    level = level + 1;
}
int main(void) {
  while (1) {
    rise();
    level = 0;
  }
}
