# Valgrind & AI Memory Tracer — Task 1

## Method

The mandatory programs for this task are `heap_example.c` and
`aliasing_example.c`. The original source files were not patched.
The following analysis is an AI-assisted draft for independent student review.

The original build failed; the successful retry used the supplied Makefile with -Wno-error=use-after-free, leaving the intentional bug and source intact.

Tool: `valgrind-3.22.0`.

Command for each executable:

```sh
valgrind --tool=memcheck --leak-check=full --show-leak-kinds=all --track-origins=yes ./PROGRAM
```

## 1. Heap example: lost ownership

Source-based prediction: on the successful allocation path, the separately
allocated name `Alice\0` (6 bytes) is definitely lost at program exit.

- `person_new`, line 14: allocates a `Person` object on the heap.
- Line 21: allocates a separate character array for its name.
- `main`, lines 66–67: frees Bob's name and then Bob's structure.
- Line 69 calls `person_free_partial(alice)`, which frees the structure
  at line 41 without freeing `p->name` first.

The memory object involved is Alice's character array, not the freed
structure. Once that structure is freed, the program has no live owner
holding the address of Alice's name. The name allocation itself remains
live but cannot be released through that lost reference. This is a memory
leak due to lost ownership, not a use-after-free of the name. In the normal
path, the allocation trace should identify `person_new` line 21 and its
caller at line 51. The failure-path cleanup also deserves review, but is
not established as an observed leak by the successful run.

Expected map (compare with Task 0):

```text
Before cleanup: alice -> Person -> name[6]
After cleanup:  Person freed; name[6] remains allocated without a live owner
```

## 2. Aliasing example: use-after-free

`make_numbers`, line 12, allocates an array of five integers. Line 17
initializes the elements. In `main`, line 34 copies the pointer from `a`
to `b`; it does not make a second allocation. Line 38 frees the one heap
array. Both aliases lose their valid target when that allocation's lifetime
ends.

The following source-level accesses violate the array's lifetime:

| Source | Classification | Memory object and cause |
| --- | --- | --- |
| `main`, line 42 | Invalid read / use-after-free | Reads `b[2]` after the array was freed. |
| `main`, line 44 | Invalid write / use-after-free | Writes `b[3]` into the freed array. |
| `main`, line 45 | Invalid read / use-after-free | Reads `b[3]` again to pass the value to `printf`. |

With a four-byte `int`, the expected access size is four bytes, and the
offsets in the formerly allocated 20-byte block are 8 and 12 bytes.
The allocation trace should point to line 12 and the free trace to line 38.
The address print on line 40 does not establish that `b` is valid.
A normal-looking output or exit status does not make the accesses safe.
A crash is not guaranteed. This is not a double-free: the source frees the
array only once. No explicit heap allocation is intentionally leaked by
this program.

Expected map (compare with Task 0):

```text
Before free: a and b -> same allocated array [0, 11, 22, 33, 44]
After free:  a and b have no live target; the array lifetime has ended
```

## 3. Uninitialized memory and limits of evidence

The array elements in `aliasing_example.c` are initialized before `free`;
the successful `person_new` path initializes the name bytes, terminator,
and age. An invalid read from freed storage is not automatically a report
of uninitialized memory. Inspect the actual logs below for any additional
warnings, including uninitialized-value diagnostics. If a warning appears,
add its category, allocation/origin and access trace, and cause here.
A clean category in one run is not proof of safety for all paths.

## 4. Critical review of AI reasoning

ChatGPT supplied an intentionally incomplete first-pass hypothesis for
critical evaluation: "The aliasing example has an invalid read at line 42
and an invalid write at line 44." This is not a complete accounting of the
source: line 45 also evaluates `b[3]` after the free at line 38. A complete
explanation must include that access and check whether the actual Memcheck
trace reports it. The value printed after freeing the array cannot establish
its continued lifetime. This is an AI-proposed correction, not a claim that
a student has already verified it independently.

Independent student review (complete before submission): compare the three
source locations, the heap allocation and cleanup locations, and the
actual output with your Task 0 maps. State in your own words which AI claims
were confirmed, which were incomplete or incorrect, and any discrepancies.

Reference: https://valgrind.org/docs/manual/mc-manual.html

## 5. Actual execution evidence

The following output is captured by this script from real program runs,
not simulated. The analysis above is source-based and must be reconciled
with this evidence before submission.

### `heap_example`: Memcheck output

```text
==3016== Memcheck, a memory error detector
==3016== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==3016== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==3016== Command: ./heap_example
==3016== Parent PID: 1
==3016== 
==3016== 
==3016== HEAP SUMMARY:
==3016==     in use at exit: 6 bytes in 1 blocks
==3016==   total heap usage: 5 allocs, 4 frees, 4,138 bytes allocated
==3016== 
==3016== 6 bytes in 1 blocks are definitely lost in loss record 1 of 1
==3016==    at 0x4885250: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==3016==    by 0x1088BF: person_new (heap_example.c:21)
==3016==    by 0x1089BB: main (heap_example.c:51)
==3016== 
==3016== LEAK SUMMARY:
==3016==    definitely lost: 6 bytes in 1 blocks
==3016==    indirectly lost: 0 bytes in 0 blocks
==3016==      possibly lost: 0 bytes in 0 blocks
==3016==    still reachable: 0 bytes in 0 blocks
==3016==         suppressed: 0 bytes in 0 blocks
==3016== 
==3016== For lists of detected and suppressed errors, rerun with: -s
==3016== ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)
```

Program output:

```text
heap_example: allocations and a deliberate leak
  alice=0x4a7f080 name=0x4a7f0d0 age=30
  bob=0x4a7f120 name=0x4a7f170 age=41
```

### `aliasing_example`: Memcheck output

```text
==3017== Memcheck, a memory error detector
==3017== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==3017== Using Valgrind-3.22.0 and LibVEX; rerun with -h for copyright info
==3017== Command: ./aliasing_example
==3017== Parent PID: 1
==3017== 
==3017== Invalid read of size 4
==3017==    at 0x108994: main (aliasing_example.c:42)
==3017==  Address 0x4a7f088 is 8 bytes inside a block of size 20 free'd
==3017==    at 0x48882A8: free (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==3017==    by 0x10897B: main (aliasing_example.c:38)
==3017==  Block was alloc'd at
==3017==    at 0x4885250: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==3017==    by 0x10888B: make_numbers (aliasing_example.c:12)
==3017==    by 0x10891F: main (aliasing_example.c:30)
==3017== 
==3017== Invalid write of size 4
==3017==    at 0x1089B4: main (aliasing_example.c:44)
==3017==  Address 0x4a7f08c is 12 bytes inside a block of size 20 free'd
==3017==    at 0x48882A8: free (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==3017==    by 0x10897B: main (aliasing_example.c:38)
==3017==  Block was alloc'd at
==3017==    at 0x4885250: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==3017==    by 0x10888B: make_numbers (aliasing_example.c:12)
==3017==    by 0x10891F: main (aliasing_example.c:30)
==3017== 
==3017== Invalid read of size 4
==3017==    at 0x1089C0: main (aliasing_example.c:45)
==3017==  Address 0x4a7f08c is 12 bytes inside a block of size 20 free'd
==3017==    at 0x48882A8: free (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==3017==    by 0x10897B: main (aliasing_example.c:38)
==3017==  Block was alloc'd at
==3017==    at 0x4885250: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==3017==    by 0x10888B: make_numbers (aliasing_example.c:12)
==3017==    by 0x10891F: main (aliasing_example.c:30)
==3017== 
==3017== 
==3017== HEAP SUMMARY:
==3017==     in use at exit: 0 bytes in 0 blocks
==3017==   total heap usage: 2 allocs, 2 frees, 4,116 bytes allocated
==3017== 
==3017== All heap blocks were freed -- no leaks are possible
==3017== 
==3017== For lists of detected and suppressed errors, rerun with: -s
==3017== ERROR SUMMARY: 3 errors from 3 contexts (suppressed: 0 from 0)
```

Program output:

```text
aliasing_example: aliasing and use-after-free (Valgrind should report it)
  a=0x4a7f080 b=0x4a7f080 a[2]=22 b[2]=22
  after free(a): b=0x4a7f080 (dangling)
  reading b[2]=22
  wrote b[3]=1234
```
