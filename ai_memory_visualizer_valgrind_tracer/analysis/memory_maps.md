# AI Memory Visualizer

## 1. Objective

This analysis examines stack frames, heap allocations, pointer
aliasing, object lifetimes, recursion, and memory deallocation.

The programs were compiled using the provided Makefile with
the following compiler flags:

`-Wall -Wextra -Werror -pedantic -std=gnu89 -g`

The memory maps use symbolic addresses rather than fixed
physical addresses because runtime addresses can vary.

## 2. Stack Example

File: stack_example.c

### Step 1: Main Function

The main function calls walk_stack(0, 3).
Each recursive call creates a separate function activation.

### Step 2: Recursive Calls

Each invocation of walk_stack has its own parameters and
local marker variable.

At maximum recursion depth, the conceptual stack is:

```text
STACK
+--------------------------------+
| walk_stack(3, 3)               |
| depth = 3                      |
| max_depth = 3                  |
| marker = 30                    |
+--------------------------------+
| walk_stack(2, 3)               |
| depth = 2                      |
| max_depth = 3                  |
| marker = 20                    |
+--------------------------------+
| walk_stack(1, 3)               |
| depth = 1                      |
| max_depth = 3                  |
| marker = 10                    |
+--------------------------------+
| walk_stack(0, 3)               |
| depth = 0                      |
| max_depth = 3                  |
| marker = 0                     |
+--------------------------------+
| main()                         |
+--------------------------------+

HEAP: No explicit dynamic allocation.
```

Each marker is a separate object with its own lifetime.
The recursive calls do not overwrite the previous markers.

### Step 3: Temporary Function Frame

During dump_frame("enter", 3), the following temporary
activation exists above walk_stack(3, 3):

```text
STACK: dump_frame
+--------------------------+
| label -> "enter"         |
| depth = 3                |
| local_int = 103          | <---+
| local_buf[0] = 'D'       |     |
| local_buf[1] = '\0'      |     |
| p_local ----------------+-----+
+--------------------------+
```

The label points to a string literal with static storage
duration, not a dynamically allocated heap object.

The pointer p_local contains the address of local_int.
Dereferencing p_local accesses the same integer object.

Only the first two elements of local_buf are initialized.
The remaining fourteen elements are not initialized.

At each depth:

| Depth | marker | local_int | local_buf[0] |
|-------|--------|-----------|--------------|
| 0     | 0      | 100       | A            |
| 1     | 10     | 101       | B            |
| 2     | 20     | 102       | C            |
| 3     | 30     | 103       | D            |

### Step 4: Function Return

When dump_frame returns, the lifetimes of local_int,
local_buf, p_local, and its parameters end.

The recursive walk_stack activation remains active.
Therefore, its marker remains valid.

The next recursive call occurs after dump_frame returns.

### Step 5: Stack Unwinding

The recursive functions return in reverse order:

```text
walk_stack(3, 3) returns -> marker 30 lifetime ends
walk_stack(2, 3) returns -> marker 20 lifetime ends
walk_stack(1, 3) returns -> marker 10 lifetime ends
walk_stack(0, 3) returns -> marker 0 lifetime ends
main() returns
```

Each exit call to dump_frame creates a new activation.
It does not restore the previous dump_frame objects.

The same stack address may be reused by different objects.
Address reuse does not extend an object's lifetime.

## 3. Heap Example

File: heap_example.c

### Step 1: Pointer Initialization

```text
STACK                    HEAP
+------------------+     Empty
| alice = NULL     |
| bob   = NULL     |
+------------------+
```

Both pointers are local variables in main.

### Step 2: Dynamic Allocation

person_new("Alice", 30) allocates a Person structure
and a separate character buffer containing the name.

person_new("Bob", 41) performs two additional allocations.

After both calls succeed:

```text
STACK                  HEAP

alice ----------------> H1: Person
                        age = 30
                        name -------> H2: "Alice\0"

bob ------------------> H3: Person
                        age = 41
                        name -------> H4: "Bob\0"
```

H1 and H3 each occupy sizeof(Person) bytes.
H2 occupies 6 bytes.
H4 occupies 4 bytes.

There are four independent heap allocations.

The local pointer p inside person_new stops existing when
the function returns, but the allocated objects remain
alive because malloc storage has an independent lifetime.

The returned pointer is assigned to alice or bob.

### Step 3: Freeing Bob

The program executes:

```c
free(bob->name);
free(bob);
```

The name allocation H4 is released first.
The Person allocation H3 is released second.

```text
STACK                  HEAP

alice ----------------> H1: Person
                        name -------> H2: "Alice\0"

bob: dangling          H3: freed
                       H4: freed
```

The bob pointer variable still exists, but its former
target no longer exists as a live allocated object.

### Step 4: Partially Freeing Alice

The program calls person_free_partial(alice).

This function only executes free(p).
It does not execute free(p->name).

```text
STACK                  HEAP

alice: dangling        H1: freed

                       H2: "Alice\0"
                       Allocated but unreachable
                       MEMORY LEAK: 6 bytes

bob: dangling          H3: freed
                       H4: freed
```

Freeing a structure does not automatically free separate
allocations referenced by its pointer members.

The program loses its remaining valid reference to H2.
Therefore, 6 bytes are leaked on the successful path.

### Correct Deallocation Order

The complete destructor should release the name before
releasing the structure:

```c
free(p->name);
free(p);
```

This is a proposed correction for explanation only.
The original source program was not modified.

## 4. Aliasing Example

File: aliasing_example.c

### Step 1: Initialization

```text
STACK                    HEAP
+------------------+     Empty
| a = NULL         |
| b = NULL         |
| n = 5            |
+------------------+
```

### Step 2: Array Allocation

make_numbers(5) allocates five integers.

The loop initializes the array as follows:

```text
Index:    0    1    2    3    4
Value:    0   11   22   33   44
```

The allocation size is 5 * sizeof(int), which is
20 bytes on a platform with four-byte integers.

The local arr pointer and i variable cease to exist
when make_numbers returns.

The heap allocation remains alive and its address
is returned to main and assigned to a.

### Step 3: Pointer Aliasing

The statement b = a copies the pointer value.

```text
STACK                    HEAP
+-------------+
| a           | ------+
+-------------+       |
                      v
                +----------------------+
                | 0 | 11 | 22 | 33 | 44|
                +----------------------+
                      ^
+-------------+       |
| b           | ------+
+-------------+
```

Both pointers refer to the same allocation.
No second array is created.

Therefore, a[2] and b[2] both access the integer 22
before the allocation is released.

### Step 4: Deallocation

The program executes free(a).

```text
STACK                    HEAP

a: dangling      - - -> Former array allocation
b: dangling      - - -> Lifetime ended by free(a)
```

There was only one allocation, and free(a) ends its
lifetime for all aliases.

The pointer variables a and b still exist in main,
but neither provides valid access to the freed array.

free does not assign NULL to either variable.

### Step 5: Invalid Read

The expression b[2] is equivalent to *(b + 2).

It attempts to read the third integer of the former
allocation after its lifetime has ended.

For four-byte integers, the intended access is eight
bytes from the former allocation's starting address.

This is a use-after-free read and undefined behavior.

### Step 6: Invalid Write

The statement b[3] = 1234 attempts to write to the
fourth integer of the former allocation.

For four-byte integers, the intended offset is 12 bytes.

This is a use-after-free write and undefined behavior.

The following printf also attempts another invalid read
through b[3].

The program might print old values, unexpected values,
terminate, or appear to work. None of these outcomes
makes the access valid.

Setting a to NULL after free would not repair b.
Both aliases must stop being used after deallocation.

## 5. AI Explanation Review and Corrections

AI assistant used: ChatGPT.

AI was used to generate conceptual memory maps and
explain allocation, aliasing, and object lifetimes.

### Correction 1: Incomplete Stack Lifetime Explanation

An earlier AI explanation described stack frames generally
but did not distinguish the lifetime of dump_frame objects
from the lifetime of the recursive walk_stack objects.

This distinction is important because dump_frame returns
before the next recursive call occurs.

The corrected analysis identifies separate temporary
dump_frame activations and persistent walk_stack
activations during recursion.

The correction was derived from the order of function
calls in stack_example.c.

### Correction 2: Heap Lifetime Oversimplification

The initial AI visualization stated that heap memory
exists until free() is called.

This explanation was incomplete because losing the last
valid pointer does not release a heap allocation.

In heap_example.c, freeing the Alice structure does not
release its separately allocated name buffer.

The corrected map shows the six-byte name allocation
remaining allocated but unreachable.

### Correction 3: Runtime Addresses and Object Identity

A memory map must not assume that different function
calls always produce different numerical stack addresses.

Stack storage can be reused after a function returns.

The corrected analysis distinguishes object lifetime
from numerical address identity and uses symbolic
addresses for conceptual heap allocations.

The runtime output is used to examine actual addresses.

### Review Status

These corrections are AI-assisted and must be independently
reviewed by the student against the source code and the
runtime observations before the manual QA review.

## 6. Conclusion

Stack objects have automatic storage duration in these
examples, and their lifetimes depend on function execution.

Heap allocations remain allocated independently of the
local pointer variables used to reference them.

Pointer assignment creates aliases rather than copies
of dynamically allocated objects.

Releasing an allocation invalidates access through every
alias that referred to that allocation.

Memory correctness requires tracking object lifetimes,
allocation ownership, pointer relationships, and the
order of deallocation.


## 7. Actual Runtime Observations


### stack_example

```text
stack_example: recursion and stack frames
[enter] depth=0
  &local_int=0x16d496d68  p_local=0x16d496d68  local_int=100
  local_buf=0x16d496d78  local_buf[0]=A
  &marker=0x16d496dc4  marker=0
[enter] depth=1
  &local_int=0x16d496d28  p_local=0x16d496d28  local_int=101
  local_buf=0x16d496d38  local_buf[0]=B
  &marker=0x16d496d84  marker=10
[enter] depth=2
  &local_int=0x16d496ce8  p_local=0x16d496ce8  local_int=102
  local_buf=0x16d496cf8  local_buf[0]=C
  &marker=0x16d496d44  marker=20
[enter] depth=3
  &local_int=0x16d496ca8  p_local=0x16d496ca8  local_int=103
  local_buf=0x16d496cb8  local_buf[0]=D
  &marker=0x16d496d04  marker=30
[exit] depth=3
  &local_int=0x16d496ca8  p_local=0x16d496ca8  local_int=103
  local_buf=0x16d496cb8  local_buf[0]=D
  &marker=0x16d496d04  marker=30
[exit] depth=2
  &local_int=0x16d496ce8  p_local=0x16d496ce8  local_int=102
  local_buf=0x16d496cf8  local_buf[0]=C
  &marker=0x16d496d44  marker=20
[exit] depth=1
  &local_int=0x16d496d28  p_local=0x16d496d28  local_int=101
  local_buf=0x16d496d38  local_buf[0]=B
  &marker=0x16d496d84  marker=10
[exit] depth=0
  &local_int=0x16d496d68  p_local=0x16d496d68  local_int=100
  local_buf=0x16d496d78  local_buf[0]=A
  &marker=0x16d496dc4  marker=0

Exit status: 0
```

### heap_example

```text
heap_example: allocations and a deliberate leak
  alice=0x1050c1c60 name=0x1050c1970 age=30
  bob=0x1050c1980 name=0x1050c1990 age=41

Exit status: 0
```

### aliasing_example

```text
aliasing_example: aliasing and use-after-free (Valgrind should report it)
  a=0x105065a90 b=0x105065a90 a[2]=22 b[2]=22
  after free(a): b=0x105065a90 (dangling)
  reading b[2]=4
  wrote b[3]=1234

Exit status: 0
```
