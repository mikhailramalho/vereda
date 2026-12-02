// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// valid-memsafety: reading a local after its block ended answers FALSE_DEREF.
int main(void) {
  char *data;
  {
    char buf[4] = "abc";
    data = buf;
  }
  return data[1];
}
