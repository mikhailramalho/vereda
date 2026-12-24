; RUN: --ub-uninit-check
; The read of a local not written on one path is reported.
; EXPECT: read of uninitialised memory
; EXPECT: ^VERIFICATION FAILED$
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_int()
declare void @__VERIFIER_assert(i32)

define i32 @main() {
  %x = alloca [4 x i8], align 4
  %n = call i32 @__VERIFIER_nondet_int()
  %c = icmp sgt i32 %n, 0
  br i1 %c, label %a, label %b
a:
  store i32 1, ptr %x, align 4
  br label %end
b:
  br label %end
end:
  %v = load i32, ptr %x, align 4
  %w = load i32, ptr %x, align 4
  %same = icmp eq i32 %v, %w
  %low = icmp ult i32 %v, 3
  %ok = and i1 %same, %low
  %z = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %z)
  ret i32 0
}
