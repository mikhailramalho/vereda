# Five Juliet _good tasks are unsafe (#1692)

Issue #1692 lists five Juliet tasks labelled true for valid-memsafety on which
Vereda reports FALSE within 0.1 s (LP64). All five still give FALSE on main
(cfe40ca82), and each verdict is right: the programs fail natively under
clang -fsanitize=address,undefined. No Vereda change follows; the labels are
wrong.

Three tasks share one cause: the task's own `ldv_strcpy` body is
`memcpy(dest, src, ldv_strlen(src))`, which copies no terminator. `printLine`
then prints the destination with `%s` and reads past the copied bytes into
uninitialised storage and, when no zero byte follows, past the object.

- `CWE789_Uncontrolled_Mem_Alloc__malloc_char_fgets_44_good`: ASan
  heap-buffer-overflow in `printLine` (line 252); ASan fills new heap blocks
  with a nonzero byte, so plain input reproduces it.
- `CWE789_Uncontrolled_Mem_Alloc__malloc_char_listen_socket_41_good`: same
  overflow (line 242) when a client sends `7`: `goodB2GSink` mallocs 7 bytes,
  copies the 5 bytes of "hello", and the string runs on.
- `CWE121_Stack_Based_Buffer_Overflow__dest_char_alloca_cpy_10_good`: the
  100-byte alloca gets 99 bytes; byte 99 is indeterminate. A plain run happens
  to find a zero there; with `-ftrivial-auto-var-init=pattern` ASan reports a
  stack-buffer-overflow in `printLine` (line 204), the path Vereda found.

The two CWE416 tasks leak: their `goodG2B` functions malloc an array, use it
and never free it, so the last pointer to it dies with the frame.

- `CWE416_Use_After_Free__malloc_free_int_08_good`: LeakSanitizer reports two
  400-byte direct leaks (`goodG2B1`, `goodG2B2`).
- `CWE416_Use_After_Free__malloc_free_struct_63_good`: LeakSanitizer reports
  an 800-byte direct leak from `goodG2B`.

Follow-up issues: none
