; RUN: --dump-ir-only
; EXPECT: %data = phi ptr .*\[ %a, %one \].*\[ null, %two \].*\[ %c, %unknown \]
; EXPECT: %current = phi ptr .*\[ %first, %entry \].*\[ %second, %back \]
; EXPECT: %previous = phi ptr .*\[ %current, %back \]
; EXPECT: %selected = phi ptr .*\[ %a, %yes \].*\[ null, %no \].*\[ %c, %dynamic \]
; EXPECT: %visible = phi ptr .*\[ %a, %no \]
; One input goes to the default edge. The tag PHI and pointer PHI have
; different operand orders. The dynamic tag can still take the live edge.
target triple = "x86_64-unknown-linux-gnu"

define ptr @dispatch(i32 %path, i32 %other, ptr %a, ptr %b, ptr %c) {
entry:
  switch i32 %path, label %unknown [ i32 1, label %one
                                      i32 2, label %two ]
one:
  br label %choose
two:
  br label %choose
unknown:
  br label %choose
choose:
  %tag = phi i32 [ 1, %one ], [ 2, %two ], [ %other, %unknown ]
  %data = phi ptr [ %c, %unknown ], [ %a, %one ], [ %b, %two ]
  switch i32 %tag, label %exit [ i32 1, label %done
                                 i32 3, label %fail ]
exit:
  br label %done
fail:
  ret ptr %c
done:
  %result = phi ptr [ %data, %choose ], [ null, %exit ]
  ret ptr %result
}

; A use on the backedge reads the previous iteration's pointer.
define ptr @iteration(i1 %again, ptr %first, ptr %second) {
entry:
  br label %header
header:
  %repeat = phi i1 [ true, %entry ], [ %again, %back ]
  %current = phi ptr [ %first, %entry ], [ %second, %back ]
  %previous = phi ptr [ null, %entry ], [ %current, %back ]
  br i1 %repeat, label %back, label %exit
back:
  br label %header
exit:
  ret ptr %previous
}

@seen = global ptr null

; The volatile store consumes its pointer regardless of the outgoing edge.
define ptr @branch(i32 %path, i1 %other, ptr %a, ptr %b, ptr %c) {
entry:
  switch i32 %path, label %dynamic [ i32 1, label %yes
                                      i32 2, label %no ]
yes:
  br label %join
no:
  br label %join
dynamic:
  br label %join
join:
  %take = phi i1 [ true, %yes ], [ false, %no ], [ %other, %dynamic ]
  %selected = phi ptr [ %a, %yes ], [ %b, %no ], [ %c, %dynamic ]
  %visible = phi ptr [ %b, %yes ], [ %a, %no ], [ %c, %dynamic ]
  store volatile ptr %visible, ptr @seen
  br i1 %take, label %done, label %skip
skip:
  br label %done
done:
  %result = phi ptr [ %selected, %join ], [ null, %skip ]
  ret ptr %result
}

define i32 @main(i32 %argc, ptr %argv) {
  %p = call ptr @dispatch(i32 %argc, i32 %argc, ptr %argv, ptr null, ptr %argv)
  %q = call ptr @iteration(i1 false, ptr %p, ptr null)
  %eq = icmp eq ptr %p, %q
  %value = call ptr @branch(i32 %argc, i1 %eq, ptr %p, ptr %q, ptr %argv)
  %r = zext i1 %eq to i32
  ret i32 %r
}
