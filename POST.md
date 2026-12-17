# What an AI Code Review Taught Me About My Own `printf`

At Holberton School we rebuilt `printf` in C from scratch: no standard library formatting, just `write()`, `va_list`, and a lot of pointer logic. My team shipped a version that passed the checker. For this project I took my own copy of that code and handed it to an AI reviewer. I asked it to review the code like a senior engineer would: correctness, edge cases, performance, and readability.

This post covers what it found, what I agreed with, and what I learned.

## The code being reviewed

My `_printf` has three parts:

- **`_printf`** walks the format string. It prints normal characters directly. When it sees a `%`, it passes the next character to a dispatcher.
- **`handle_spec`** is the dispatcher. It looks up the specifier in a table of `{character, function pointer}` pairs and calls the matching print function.
- **The print functions** are `print_char`, `print_string` and `print_percent`. Each one takes the next argument with `va_arg` and returns how many characters it printed.

It compiles cleanly with `gcc -Wall -Werror -Wextra -pedantic -std=gnu89` and passes Betty with no errors or warnings. So I expected a quiet review. It wasn't one.

## What the AI review found

### 1. A missing feature: `%d` and `%i`

My version only handles `%c`, `%s` and `%%`. When I tested it side by side with the real `printf`:

```
_printf("%d", 42)   ->  %d
printf("%d", 42)    ->  42
```

The dispatcher doesn't know `d`, so it falls back to printing the specifier literally. That fallback is correct for truly unknown specifiers like `%r`. But integers are core to the project, so this is the biggest gap. The AI also pointed out the trap in implementing it: `INT_MIN` (`-2147483648`). Negating it as an `int` overflows. The safe way is to convert the number to an `unsigned int` first and print its magnitude.

### 2. One system call per character

`_putchar` calls `write(1, &c, 1)`, so printing a 1,000-character string means 1,000 system calls. Each system call switches from user mode to kernel mode, which costs far more than copying a byte into memory. The real `printf` avoids this with a buffer: it collects characters in memory and flushes them with a single `write()` when the buffer is full or printing is done. The suggested fix is a local 1024-byte buffer. That one change makes the function much faster without changing its output at all.

### 3. Ignoring write errors

`write()` returns `-1` when it fails (for example, when stdout is closed). My code doesn't check for that:

- `print_string` adds 1 to `count` for every character, even if the write failed.
- `_printf` adds whatever `_putchar` returns, so a failure would subtract 1 from the count instead of reporting an error.

The real `printf` returns `-1` when output fails. My version returns a count that looks plausible but is wrong. This was my favourite finding, because no checker test caught it. You only find it by asking "what if this call fails?"

### 4. Small things that add up

- **The specifier table is rebuilt on every call.** `specs[]` is a local array inside `handle_spec`, so the program sets it up again for every `%` it reads. Declaring it `static const` builds it once.
- **The README is a placeholder.** It's one line. A README should explain the prototype, the supported specifiers, the return value, how to compile, and include an example.
- **No man page.** The project expects a `man_3_printf` page, and mine doesn't have one.

### What the review confirmed was right

Not everything was a problem, and the review said so:

- `NULL` strings print `(null)`, the same as glibc.
- A format string ending in a lone `%` returns `-1`.
- A `NULL` format returns `-1` before `va_start` is ever called.
- `va_end` is called on every exit path, including the early error return.
- Passing `va_list *` (a pointer) instead of `va_list` lets each print function advance the same argument list safely.
- The function-pointer table makes adding a new specifier a one-line change.

## What I learned

**"Passes the checker" and "correct" are different things.** The checker tests what the output looks like. It doesn't test what happens when `write()` fails, and it doesn't measure how many system calls I make. A good review asks those questions.

**System calls are expensive.** Before this, `write(1, &c, 1)` looked harmless to me. Now I understand why every serious I/O library buffers its output.

**Edge cases live at the limits of types.** `INT_MIN` can't be negated as an `int`. That single fact explains why so many `printf` implementations print numbers using unsigned integers.

**An AI review is a starting point, not a verdict.** I didn't accept everything blindly. For example, my side-by-side test flagged `%r` as a mismatch. I looked into it: on macOS the system `printf` prints just `r`, but glibc on Linux (which Holberton uses) prints `%r`, so my behaviour is right for our target. Testing each claim myself was the most valuable part of the exercise.

## Next steps

My improvement plan, in priority order:

1. Add `%d` and `%i`, handling `INT_MIN` through an unsigned magnitude.
2. Replace per-character `write()` calls with a 1024-byte buffer.
3. Make `_printf` return `-1` when a write fails.
4. Make the specifier table `static const`.
5. Write a proper README and the `man_3_printf` page.

Rebuilding a function that most programmers use every day without thinking about it, and then having it reviewed, showed me how much engineering is hidden inside one line of `printf("%d\n", n);`.

---

*Repository: [github.com/ABDULLAH-AQ/holbertonschool-printf](https://github.com/ABDULLAH-AQ/holbertonschool-printf)*

*#HolbertonSchool #C #Programming #CodeReview #AI*
