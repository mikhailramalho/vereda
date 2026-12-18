# pthread_exit in a program without workers

On 6399848e0, both the direct and function-pointer versions of #2174
reported VERIFICATION SUCCESSFUL on ILP32 and LP64. The destructor contains
a failing assertion. The walk selected by pthread_create was the only one
that dispatched key cleanup, so #2173 could resolve the callback but a
program without a worker never reached it.

Use the same thread model selection in the IR preparation, driver and
walker. In addition to programs using pthread_create, select modules using
both external pthread_key_create and pthread_exit. This gives the callback
the same memory and key lifetime model as worker cleanup and prevents a
sequential proof from bypassing it. The selection is conservative across
paths. A program with both calls can incur the restrictions of bounded
thread exploration even if they never occur on the same path.

The existing main exit guard determines whether cleanup actually runs.
A regression returns from main on one path and deletes the key before
pthread_exit on the other. Neither should call the destructor. Another
checks the callback argument, cleared key and current thread-local value.
The two failing cases check the assertion identifier in the callback.
