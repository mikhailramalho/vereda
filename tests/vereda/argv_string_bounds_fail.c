// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^  FAILED       \[main\.array-bounds-violated\.\d+\]  line 11  dereference failure: array bounds violated$
// EXPECT: ^VERIFICATION FAILED$
// Each argv[i] is a string, an object that ends at its NUL (C17
// 5.1.2.2.1p2): a read past a short argument is out of bounds, though it
// stays below the 4,096 bytes an argument may have (#863).
int main(int argc, char **argv) {
  if (argc < 2 || argv[1][0] == 0)
    return 0;
  return argv[1][2];
}
