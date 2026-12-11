; RUN: --dump-ir-only
; EXPECT: %forwarded = call i32 @mixed\(i32 %next\)
; EXPECT: %effectful = call i32 @mixed\(i32 %next\)
; EXPECT: store volatile i32 %effectful, ptr @sink
; EXPECT: %answer = phi i32
; EXPECT-NOT: tailrecurse:
; Even an exact forwarding arm must stay untouched when another arm has
; a post-call effect. In particular, the clone's normalization must not leak.
target triple = "x86_64-unknown-linux-gnu"
@sink = global i32 0

define i32 @mixed(i32 %n) {
entry:
  %base = icmp eq i32 %n, 0
  br i1 %base, label %done, label %choose
done:
  ret i32 0
choose:
  %next = sub i32 %n, 1
  %odd = icmp eq i32 %n, 1
  br i1 %odd, label %left, label %right
left:
  %forwarded = call i32 @mixed(i32 %next)
  br label %merge
right:
  %effectful = call i32 @mixed(i32 %next)
  store volatile i32 %effectful, ptr @sink
  br label %merge
merge:
  %answer = phi i32 [ %forwarded, %left ], [ %effectful, %right ]
  br label %return
return:
  ret i32 %answer
}

define i32 @main() {
  %value = call i32 @mixed(i32 2)
  ret i32 %value
}
