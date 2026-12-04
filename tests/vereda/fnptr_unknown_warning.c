// Each call through a pointer that may be no function of the program is
// named once, with where it is, however often the walk reaches it (#825).
// RUN: --unwind 4
// EXPECT: ^\[WARNING\] call through a pointer to no function of the program at file \S*fnptr_unknown_warning\.c line 14 column 7 function main$
// EXPECT: ^\[WARNING\] call through a pointer to no function of the program at file \S*fnptr_unknown_warning\.c line 15 column 11 function main$
// EXPECT-NOT: (?s)line 14 column 7 function main$.*line 14 column 7 function main$
// EXPECT-NOT: __vereda_unknown_target
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int (*callback)(int);
int main(void) {
  int sum = 0;
  for (int i = 0; i < 3; i++)
    sum +=
      callback(i);
  int r = callback(sum);
  return r * 0;
}
