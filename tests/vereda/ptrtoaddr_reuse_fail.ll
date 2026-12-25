; RUN: --unwind 2
; EXPECT: ^VERIFICATION FAILED$
; A new block may take the address of a freed one, and ptrtoaddr gives that
; address as ptrtoint does.
target triple = "x86_64-unknown-linux-gnu"

define i32 @main() {
  %p = call ptr @malloc(i64 4)
  %a = ptrtoaddr ptr %p to i64
  call void @free(ptr %p)
  %q = call ptr @malloc(i64 4)
  %b = ptrtoaddr ptr %q to i64
  %some = icmp ne i64 %a, 0
  %same = icmp eq i64 %a, %b
  %bad = and i1 %some, %same
  br i1 %bad, label %error, label %done

error:
  call void @reach_error()
  unreachable

done:
  ret i32 0
}

declare ptr @malloc(i64)
declare void @free(ptr)
declare void @reach_error()
