; RUN: -m32 --property termination --unwind 6
; RUN: -m64 --property termination --unwind 6
; EXPECT: ^UNKNOWN$
; EXPECT-NOT: ^FALSE_TERMINATION$
; The malformed slot read may disappear during preparation.
@cursor = global ptr poison, align 8
define i32 @main() {
entry:
  %p = load ptr, ptr @cursor, align 8
  br label %loop
loop:
  br label %loop
}
