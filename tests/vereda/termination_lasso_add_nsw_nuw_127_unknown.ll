; RUN: --unwind 6 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; A modular back edge exists, but each trip violates a no-wrap promise.
define i32 @main() {
entry:
  br label %loop
loop:
  %result = add nsw nuw i8 127, 1
  %test = icmp eq i8 %result, 42
  br i1 %test, label %end, label %loop
end:
  ret i32 0
}
