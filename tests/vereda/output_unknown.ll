; EXPECT: ^\[RESULTS\]\n\nProperties: 0 checked, 0 passed, 0 failed, 0 not checked$
; EXPECT: ^VERIFICATION UNKNOWN: incomplete:
; EXPECT-NOT: VERIFICATION SUCCESSFUL|\[COUNTEREXAMPLE\]
declare i32 @pthread_create()
define i32 @main() {
  %x = call i32 @pthread_create()
  ret i32 %x
}
