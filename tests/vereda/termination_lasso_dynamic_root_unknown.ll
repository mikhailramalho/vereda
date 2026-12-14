; From #1750
; EXPECT: ^FALSE_TERMINATION$
; EXPECT-NOT: ^TRUE$
; RUN: -m32 --property termination --unwind 6
; RUN: -m64 --property termination --unwind 6
; The second GEP has a loaded base, outside the closed set of globals.
; The input audit must run before dead instructions disappear.
@a = global [3 x i32] zeroinitializer, align 4
@cursor = global ptr @a
define i32 @main() {
entry:
  br label %loop
loop:
  %n = phi i32 [ 0, %entry ], [ %next, %loop ]
  %i = and i32 %n, 3
  %p = getelementptr inbounds i8, ptr @a, i32 %i
  %base = load ptr, ptr @cursor
  %q = getelementptr inbounds i8, ptr %base, i32 %i
  %x = load i8, ptr %q
  %inc = add i32 %n, 1
  %next = and i32 %inc, 3
  br label %loop
}

; Vereda: unmet EXPECT: ^FALSE_TERMINATION$
; MODE: FUTURE
; Vereda: verdict FAILED
