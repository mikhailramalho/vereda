; RUN: --property unreach-call --max-k-step 1
; EXPECT: Summarised
; EXPECT: ^VERIFICATION SUCCESSFUL$
; The header selects the exit destination without a PHI.
target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
declare void @reach_error()
define i32 @main() {
entry:
  br label %header
header:
  %i = phi i32 [ 0, %entry ], [ %inc, %back ]
  %inc = add i32 %i, 1
  %stop = icmp eq i32 %inc, 1000
  %tag = select i1 %stop, i32 7, i32 13
  %encoded = xor i32 %tag, 42
  switch i32 %encoded, label %invalid [i32 45, label %done i32 39, label %back]
back:
  br label %header
done:
  %bad = icmp ne i32 %inc, 1000
  br i1 %bad, label %fail, label %exit
fail:
  call void @reach_error()
  br label %exit
exit:
  ret i32 0
invalid:
  unreachable
}
