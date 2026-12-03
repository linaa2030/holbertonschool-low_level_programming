# AI Memory Visualizer — Task 0 (draft for student review)

## Method and evidence

Source: the supplied, unmodified programs and Makefile. AI-assisted analysis
was performed with ChatGPT. The AI ran the programs in a Linux environment
with GCC 14.2.0, not on the student's computer. `make` built the stack
and heap examples but stopped at the intentional use-after-free warnings
in the aliasing example because `-Werror` was enabled. For observation only,
the AI used the same Makefile with `-Wno-error=use-after-free` appended to
CFLAGS for the aliasing target. No source code was modified. No Valgrind
was used for this task.

## 1. stack_example.c (mandatory)

`main` (lines 32–36) calls `walk_stack(0, 3)`. Each call to `walk_stack`
(lines 19–30) has its own parameters `depth`, `max_depth`, and local
`marker`. It calls `dump_frame` before and after the recursive call.
Each invocation of `dump_frame` (lines 3–17) creates a separate automatic
`local_int`, `local_buf[16]`, and `p_local`. The pointer aliases `local_int`
within that invocation. Only the first two elements of `local_buf` are
initialized; the rest are not read. The string literals have static
storage duration. No explicit heap allocation occurs.

Conceptual map at the deepest `dump_frame("enter", 3)` call:

```
Stack (active calls, newest first)
dump_frame: depth=3, local_int=103, local_buf="D", p_local -> local_int
walk_stack: depth=3, max_depth=3, marker=30
walk_stack: depth=2, max_depth=3, marker=20
walk_stack: depth=1, max_depth=3, marker=10
walk_stack: depth=0, max_depth=3, marker=0
main
Heap: no explicit allocation by this program
```

After `dump_frame` returns its automatic objects cease to exist.
Each `walk_stack` frame remains alive until its own return. The depth-3
call does not recurse further, and the exit calls occur in reverse order.
Each exit `dump_frame` creates fresh automatic objects, even if their
addresses match the enter call.

Observed AI-side execution (address columns omitted):

| Event | Depth | local_int | local_buf[0] | marker |
| --- | --- | --- | --- | --- |
| enter | 0 | 100 | A | 0 |
| enter | 1 | 101 | B | 10 |
| enter | 2 | 102 | C | 20 |
| enter | 3 | 103 | D | 30 |
| exit | 3 | 103 | D | 30 |
| exit | 2 | 102 | C | 20 |
| exit | 1 | 101 | B | 10 |
| exit | 0 | 100 | A | 0 |

The address printed for `p_local` equalled `&local_int` in each invocation.
For depth 3, both enter and exit printed `0x7ffda07f9bb4` for `local_int`.
This shows address reuse in this run, not continuous object lifetime.
Exact addresses and stack layout are implementation-dependent.

## 2. aliasing_example.c (mandatory)

`main` initially has automatic variables `a = NULL`, `b = NULL`, `n = 5`.
`make_numbers` allocates five integers on the heap (lines 12–19), initializes
them, and returns the pointer. Its local pointer `arr` expires upon return,
but the allocated array remains alive.

Before `free(a)` (lines 30–36):

```
Stack: main
a ---+
     +----> Heap H1: [0, 11, 22, 33, 44]
b ---+
n = 5
```

`b = a` copies a pointer, not an array. Both pointers refer to H1.
`main` is responsible for releasing the allocation once.

After `free(a)` (line 38):

```
Stack: a and b are dangling pointer variables
Heap: H1 lifetime ended; no live array remains
```

The pointer variables themselves remain in scope, but their former
target is no longer live. Their values are indeterminate under C's
lifetime rules; the diagram does not imply they may safely be evaluated.
The pointer print at line 40 is not a reliable validity check.
Line 42 reads freed storage; line 44 writes freed storage; line 45
reads it again. These accesses have undefined behavior.

Observed AI-side run (not guaranteed on another run):

```
a=0x7f9e58222000 b=0x7f9e58222000 a[2]=22 b[2]=22
after free(a): b=0x7f9e58222000 (dangling)
reading b[2]=22
wrote b[3]=1234
```

The program returned 0 in that execution. The apparently normal values
and exit status do not establish valid access or memory safety.

## 3. heap_example.c (optional for Task 0)

On successful allocation, `person_new` creates a `Person` and a separate
character array for the name (lines 14–33). The pointers `alice` and `bob`
in `main` refer to distinct structures.

```
Stack: alice -> Heap H1: Person {name -> H2: "Alice\\0", age=30}
       bob   -> Heap H3: Person {name -> H4: "Bob\\0", age=41}
```

Lines 66–67 release Bob's name and then the structure. Line 69 calls
`person_free_partial(alice)`, which frees only the structure (line 41).
Alice's separately allocated six-byte name is left allocated and the
program loses its reference to it. This is a source-based leak diagnosis,
not a Valgrind measurement. The allocation-failure cleanup can also leak
the name of a successfully constructed person.

The AI-side run printed both people with ages 30 and 41 and returned 0.

## 4. Student-computer execution evidence (macOS, VS Code terminal)

Transcribed from the student's terminal screenshot, not from a simulated run.
The normal stack run showed the following values on both entry and exit:

| Depth | local_int | local_buf[0] | marker | &local_int / p_local | &marker |
| --- | --- | --- | --- | --- | --- |
| 0 | 100 | A | 0 | 0x16f54ab58 | 0x16f54abb4 |
| 1 | 101 | B | 10 | 0x16f54ab18 | 0x16f54ab74 |
| 2 | 102 | C | 20 | 0x16f54aad8 | 0x16f54ab34 |
| 3 | 103 | D | 30 | 0x16f54aa98 | 0x16f54aaf4 |

Entry order was 0, 1, 2, 3; exit order was 3, 2, 1, 0.
The values and pointer relationships agree with the source analysis.
The addresses are observations from this specific run, not guarantees.

The student's earlier aliasing run, also visible in the screenshot, printed:

```
a=0x100e85a00 b=0x100e85a00 a[2]=22 b[2]=22
after free(a): b=0x100e85a00 (dangling)
reading b[2]=7
wrote b[3]=1234
```

Unlike the AI-side run, the freed-memory read appeared to produce 7.
Neither value is guaranteed; the source establishes use-after-free,
not the cause of the particular observed value. The successful-looking
write does not prove that the target is valid.

The student's heap run printed Alice's age as 30 and Bob's as 41, with
separate addresses for their structures and names. These printed values
alone cannot establish whether all allocations were subsequently freed.
The source-based leak diagnosis above remains applicable. No student-side
Valgrind output or build transcript was supplied for this task.

## 5. Critical review of AI assistance — student verification required

Earlier ChatGPT description (translated from Arabic): Stack is memory
for local variables and function calls, typically. This was broadly
correct but incomplete for this particular program: it did not explain
that `dump_frame` returns before the recursive `walk_stack` call begins,
or that the enter and exit calls create distinct automatic objects.

Proposed correction: distinguish the lifetime of `walk_stack`'s marker
from the shorter lifetime of each `dump_frame` invocation, as shown
above. The source at lines 21–29 and the observed repeated addresses
support this distinction; repeated addresses alone cannot prove object
identity or lifetime.

Student review (complete after independently running and inspecting the
programs): review the actual output transcribed above, identify which claims you verified,
and explain in your own words the omission and correction above (or
another genuine AI error or omission you independently identified).
Do not describe this AI-proposed review as a manual student review
until you have actually performed it.
