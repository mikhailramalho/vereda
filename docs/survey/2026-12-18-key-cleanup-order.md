# Clearing thread-specific values in glibc slot order

In #2192 a destructor reads a lower-numbered key with no callback.
Keeping that value throughout cleanup hid the failure. Allowing arbitrary
clear positions instead produced a false alarm when a worker created a
higher-numbered key and the destructor expected its value to remain set.

Model glibc's ascending slot scan. Key creation takes the lowest free
slot, so deleting and recreating a key can change the relative cleanup
order. The solver determines key numbers from the schedule. Count the
callbacks with smaller numbers to find each position, breaking ties by
generation. The lifetime test allows only the active generation to run.
Clear each value before invoking its callback, including a callback
selected through a function pointer that resolves to null.

Plain slots between two callbacks can be cleared together. For a key
published by a worker still to be walked, use the numeric slot passed
to pthread_setspecific to position that clear. A reassignment after the
slot's turn survives until the next pass. Run at most four passes.

## Verification

With #2183 on main, both ILP32 and LP64 return FALSE_REACH under
unreach-call on the main-only example in #2192. The worker-published
higher slot in the review's p05 retains its value during the callback,
matching native glibc. Its inverse p05f fails. The slot replacement
regression checks the callback order after deleting slot zero and
registering a new callback there after the callback in slot one.
