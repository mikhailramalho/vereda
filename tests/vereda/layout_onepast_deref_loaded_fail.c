// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// MODE: KNOWNBUG
// Vereda: verdict SUCCESSFUL
// p is loaded from memory, so comparing it with b makes neither a nor b
// observed (an equality compare of a pointer no allocation site explains is
// not counted), and the gapped chain keeps b off one past a. A plain native
// build places b there (layout_onepast_pointer_fail), so the write is
// reachable and invalid.
char a[4], b[4];
int main(void) {
  char *volatile p = a + 4;
  if (p == b) *p = 1;
  return 0;
}
