; From #1744
; EXPECT: ^FALSE_TERMINATION$
; EXPECT-NOT: ^TRUE$
; RUN: -m64 --property termination --unwind 6
; Each successful iteration obtains a different object.
target datalayout = "e-p:64:64"
declare ptr @malloc(i64)
define i32 @main() {
entry:
  br label %allocate
allocate:
  %p = call ptr @malloc(i64 8)
  %ok = icmp ne ptr %p, null
  br i1 %ok, label %init, label %exit
init:
  %q = getelementptr i8, ptr %p, i64 4
  store i32 1, ptr %q, align 4
  br label %loop
loop:
  %x = load i32, ptr %q, align 4
  %next = xor i32 %x, 2
  store i32 %next, ptr %q, align 4
  %again = icmp ne i32 %next, 0
  br i1 %again, label %allocate, label %exit
exit:
  ret i32 0
}

; Vereda: unmet EXPECT: ^FALSE_TERMINATION$
; MODE: FUTURE
; Vereda: verdict FAILED
