# Preserve stack observations across concurrent execution

The SC preparation pass exempted all addresses rooted at allocas from
volatile marking. Combining adjacent reads can erase the only observation
of a worker writing its argument between them. The creator's stack address
can be shared even when each access in the creator names the alloca directly.

Cache capture information per allocation before changing its accesses.
Promotable allocas keep ordinary SSA promotion. Exposed stack addresses
receive the same protection as global storage. This also marks the private
deadline handed to a timed wait. The transparent wait helper now checks
stack publication directly and continues to reject atomic stores.

On ccaf8b637 both the scalar and array versions of #2502 returned TRUE
at 32 and 64 bits. All four return FALSE_REACH with the change. For native
replay the test starts the worker between the two loads to force this order.
The six native SC groups passed. After adjusting the timed-wait helper,
all 1,042 selected SC, pthread, thread, mutex and barrier tests passed.

Follow-up issues: none.
