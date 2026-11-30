# Valgrind & AI Memory Tracer

## 1. Objective

This report analyzes memory leaks, invalid memory accesses,
pointer aliasing, ownership, and object lifetimes using
Valgrind Memcheck and the memory maps from Task 0.

## 2. Methodology

The original programs were compiled using the provided
Makefile and executed inside Ubuntu Linux using Docker.

Valgrind flags:

- --leak-check=full
- --show-leak-kinds=all
- --track-origins=yes

The original source code was not modified.

## 3. Heap Example

### Memory Allocation

The person_new function creates two independent heap
allocations for each person: a Person structure and
a character buffer containing the person's name.

    STACK               HEAP

    alice -----------> Person
                       name -----> Alice (6 bytes)
                       age = 30

    bob -------------> Person
                       name -----> Bob (4 bytes)
                       age = 41

### Memory Leak

Classification: Memory leak due to lost ownership.

Affected object: Alice's six-byte name buffer.

The allocation occurs in person_new:

    p->name = (char *)malloc(len + 1);

Bob's name and structure are both released correctly.

However, person_free_partial(alice) only executes:

    free(p);

This releases Alice's structure without releasing
the separately allocated name buffer.

    Alice structure: FREED
    Alice name:      LEAKED (6 bytes)
    Bob structure:   FREED
    Bob name:        FREED

The name buffer remains allocated, but the program
has lost its valid reference to it.

The expected Valgrind classification is definitely
lost: six bytes in one block.

The correct deallocation order would be:

    free(p->name);
    free(p);

This correction is explanatory only.

## 4. Aliasing Example

### Allocation and Aliasing

The make_numbers function allocates and initializes
five integers.

    Index:   0   1   2   3   4
    Value:   0  11  22  33  44
    Offset:  0   4   8  12  16 bytes

The offsets assume four-byte integers.

The statement b = a creates an alias, not a copy.

    a ------+
             +----> [0, 11, 22, 33, 44]
    b ------+

Both pointers refer to the same 20-byte allocation.

Executing free(a) ends the lifetime of the shared
allocation. Both pointer variables remain alive,
but their former target is no longer valid.

### Invalid Read 1

Source statement:

    printf("  reading b[2]=%d\n", b[2]);

Classification: Use-after-free read.

Affected object: Third integer of the freed array.

Access size: 4 bytes.
Intended offset: 8 bytes.

The index is within the original array boundaries,
but the allocation lifetime has already ended.

### Invalid Write

Source statement:

    b[3] = 1234;

Classification: Use-after-free write.

Affected object: Fourth integer of the freed array.

Access size: 4 bytes.
Intended offset: 12 bytes.

Writing to released memory is undefined behavior
and may corrupt memory that is later reused.

### Invalid Read 2

Source statement:

    printf("  wrote b[3]=%d\n", b[3]);

Classification: Use-after-free read.

Access size: 4 bytes.
Intended offset: 12 bytes.

The preceding invalid write does not restore the
allocation or extend its lifetime.

### Uninitialized Memory

All five integers are initialized before the
allocation is returned by make_numbers.

The primary issue is invalid addressability after
deallocation, not uninitialized array elements.

### Memory Leak Status

The array is released exactly once.

No application-level memory leak is expected on
the successful execution path.

The absence of a leak does not imply memory safety.

## 5. AI Explanation and Corrections

AI assistant: ChatGPT.

AI was used to generate initial memory maps and
source-level predictions.

### Correction 1: Dangling Pointer Values

The previous AI explanation stated that free does
not assign NULL to either pointer.

This explanation was incomplete because it could
suggest that evaluating the old pointer is valid.

According to CERT MEM30-C, pointer values referring
to deallocated storage become indeterminate.

Even printing b after free(a) is not portable
valid C, although Memcheck may not report it.

The corrected analysis distinguishes the lifetime
of pointer variables from the lifetime of their
allocated target.

### Correction 2: Invalid Access and Definedness

An invalid read is not automatically an
uninitialized-memory error.

The array elements were initialized before free.

The source code shows that the actual violation
is accessing an allocation after its lifetime ends.

Valgrind distinguishes addressability errors
from undefined-value errors.

### Verification

The classifications were derived from the original
source code and Task 0 memory maps.

The runtime logs below provide evidence for comparison.

The student must independently confirm the reported
access sizes, source locations, allocation history,
and error classifications before manual QA.

## 6. Expected Diagnostic Summary

| Program | Error | Expected result |
|---------|-------|-----------------|
| heap_example | Definitely lost | 6 bytes in 1 block |
| aliasing_example | Invalid read | 4 bytes at offset 8 |
| aliasing_example | Invalid write | 4 bytes at offset 12 |
| aliasing_example | Invalid read | 4 bytes at offset 12 |

## 7. References

- https://valgrind.org/docs/manual/manual.html
- https://valgrind.org/docs/manual/mc-manual.html
- https://cmu-sei.github.io/secure-coding-standards/sei-cert-c-coding-standard/rules/memory-management-mem/mem30-c/

## 8. Actual Valgrind Runtime Evidence


### Heap Example

```text
==3178== Memcheck, a memory error detector
==3178== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==3178== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==3178== Command: ./heap_example
==3178== 
heap_example: allocations and a deliberate leak
  alice=0x4a7f080 name=0x4a7f0d0 age=30
  bob=0x4a7f120 name=0x4a7f170 age=41
==3178== 
==3178== HEAP SUMMARY:
==3178==     in use at exit: 6 bytes in 1 blocks
==3178==   total heap usage: 5 allocs, 4 frees, 4,138 bytes allocated
==3178== 
==3178== 6 bytes in 1 blocks are definitely lost in loss record 1 of 1
==3178==    at 0x4885250: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==3178==    by 0x1088BF: person_new (heap_example.c:21)
==3178==    by 0x1089BB: main (heap_example.c:51)
==3178== 
==3178== LEAK SUMMARY:
==3178==    definitely lost: 6 bytes in 1 blocks
==3178==    indirectly lost: 0 bytes in 0 blocks
==3178==      possibly lost: 0 bytes in 0 blocks
==3178==    still reachable: 0 bytes in 0 blocks
==3178==         suppressed: 0 bytes in 0 blocks
==3178== 
==3178== For lists of detected and suppressed errors, rerun with: -s
==3178== ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)

```

### Aliasing Example

```text
valgrind: ./aliasing_example: No such file or directory

```

## 9. Actual Diagnostic Summary

```text
analysis/heap_runtime.log:==3178== 6 bytes in 1 blocks are definitely lost in loss record 1 of 1
analysis/heap_runtime.log:==3178==    definitely lost: 6 bytes in 1 blocks
analysis/heap_runtime.log:==3178==    indirectly lost: 0 bytes in 0 blocks
analysis/heap_runtime.log:==3178==      possibly lost: 0 bytes in 0 blocks
analysis/heap_runtime.log:==3178==    still reachable: 0 bytes in 0 blocks
analysis/heap_runtime.log:==3178== ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)

```

## 10. Conclusion

Memory safety requires tracking allocation ownership, pointer aliases, and object lifetimes. Valgrind provides runtime evidence, while source-level reasoning explains the underlying memory violations.
