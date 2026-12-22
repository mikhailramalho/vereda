; RUN: -m32 --unwind 6 --termination --prune-const-writes
; RUN: -m64 --unwind 6 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The malformed slot read may disappear during preparation.
@cursor = global ptr poison, align 8
define i32 @main() {
entry:
  %p = load ptr, ptr @cursor, align 8
  br label %loop
loop:
  br label %loop
}
