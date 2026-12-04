; RUN: --property-file %S/properties/valid-memsafety.prp
; EXPECT: ^TRUE$
; Both allocation failures of each iteration reach one block that exits,
; whose phi picks what to keep: the list so far, or the node this iteration
; made, which points to it. The phi is all the global holds when the program
; exits, and without debug records no other value is a root, so each failure
; must be walked with its own edge's value of the phi (#880).
@kept = global ptr null

declare ptr @malloc(i64)
declare void @exit(i32) noreturn

define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %next ]
  %head = phi ptr [ null, %entry ], [ %m, %next ]
  %n = call ptr @malloc(i64 8)
  %nfail = icmp eq ptr %n, null
  br i1 %nfail, label %fail, label %one
one:
  store ptr %head, ptr %n
  %m = call ptr @malloc(i64 8)
  %mfail = icmp eq ptr %m, null
  br i1 %mfail, label %fail, label %next
next:
  store ptr %n, ptr %m
  %i1 = add i32 %i, 1
  %more = icmp slt i32 %i1, 3
  br i1 %more, label %loop, label %done
done:
  store ptr %m, ptr @kept
  ret i32 0
fail:
  %held = phi ptr [ %head, %loop ], [ %n, %one ]
  store ptr %held, ptr @kept
  call void @exit(i32 1)
  unreachable
}
