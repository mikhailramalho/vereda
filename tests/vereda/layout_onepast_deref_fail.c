// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --multi-property
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 2 checked, 0 passed, 2 failed
char a[4], b[4];
// The conditional write must remain invalid even when equality holds.
// The final write also gives ASan a witness when redzones prevent equality.
// p stays a value Vereda can attribute to a: an equality compare of a
// pointer loaded from memory makes neither object observed.
int main(void) {
  char *p = a + 4;
  if (p == b) *p = 1;
  *p = 1;
  return 0;
}
