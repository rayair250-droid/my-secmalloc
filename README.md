# my_secmalloc — a security-hardened drop-in `malloc`

A from-scratch reimplementation of the C dynamic memory allocator (`malloc` / `free` /
`calloc` / `realloc`), built as a **security-hardened, LD_PRELOAD-able** replacement for the
system allocator. The goal isn't raw speed — it's **making heap corruption detectable**.

## Security design

- **Separated metadata & data pools.** Bookkeeping (block metadata) lives in its own `mmap`-ed
  pool, physically isolated from user data. A classic heap overflow that smashes inline metadata
  (the usual glibc attack surface) can't reach the bookkeeping here.
- **Per-block canaries.** Every allocation carries a 32-byte canary. On `free`/`realloc` the
  canary is checked; a mismatch means the buffer was overflowed → the allocator detects the
  corruption instead of silently continuing.
- **Explicit block states** (`FREE` / `BUSY`) with `split_block` for splitting and reuse, and
  16-byte alignment.
- **Optional logging** (`my_log`) gated by environment, for tracing allocations during analysis.

## Layout

```
example/
  include/   my_secmalloc.h            # public API (malloc/free/calloc/realloc)
             my_secmalloc.private.h    # internals: metadata_t, canaries, pools
  src/       my_secmalloc.c            # the allocator
  test/      test.c                    # functional tests
heap_overflow/                         # PoC: triggers & detects a heap overflow
  heap_overflow.cc, overflow.py
tests/       hook_malloc.c             # LD_PRELOAD hook to interpose the allocator
```

## Build & use

```bash
# build the shared library
cd example && make           # produces libmy_secmalloc.so

# interpose it on any program (no recompilation needed)
LD_PRELOAD=./libmy_secmalloc.so ./your_program

# run the functional tests
cd example && make test

# see the overflow detection in action
cd heap_overflow && make && python3 overflow.py
```

## Why it's interesting

It exercises the exact mechanics attackers and defenders care about on the heap: metadata
placement, canary-based corruption detection, and `mmap` pool management. It pairs an allocator
with a **working heap-overflow PoC** that the allocator then catches — offense and defense in one
project.

---

*Originally a systems-programming project (2024–2025). Cleaned up for portfolio: compiled
artifacts removed, sources only.*
