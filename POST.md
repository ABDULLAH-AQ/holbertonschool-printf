# Can an AI Review Systems Code? Testing an AI Code Review of My printf

### I asked an AI to review my C implementation of printf, then tested every claim it made. It read my code better than I did, and still got the operating system wrong.

---

## 1. Introduction

At Holberton School, we re-implemented the C library's `printf` as `_printf`. The rules were strict: C89 (`gnu89`), `-Wall -Werror -Wextra -pedantic`, Betty style, and only `write`, `malloc`, `free` and the `va_*` macros allowed.

My implementation supports `%c`, `%s` and `%%`. It has three parts:

- `_printf` walks the format string.
- `handle_spec` looks up each conversion specifier in a table of `{character, function pointer}` pairs.
- The print functions call `_putchar`, which wraps `write(1, &c, 1)`.

It compiles cleanly, passes Betty, and produces the right output.

For this project I asked an AI to review that code, and then tested what it said. The goal was not to collect suggestions. It was to find out which claims hold up when you run the code, which are wrong, and what that means for using AI on low-level C.

**Scope:** three source files (`main.h`, `_printf.c`, `print_functions.c`), 150 lines in total. I turned every testable claim into a small program and ran it on macOS and on Linux (glibc 2.35, in Docker). The prompt, the AI's unedited reply and all test programs are in the repository: https://github.com/ABDULLAH-AQ/holbertonschool-printf/tree/main/ai_review

## 2. Focus Area: Error Handling and System-Call Usage

I chose **error handling and system-call usage**, for three reasons:

1. **It is where C is most unforgiving.** In Java or Python, a failed write raises an exception that is hard to ignore. In C, `write()` just returns `-1`, and nothing happens unless you check it. Bugs here are silent.
2. **The checker cannot see it.** The checker compares what appears on stdout. It never closes stdout to see what `_printf` returns, and it never counts system calls. Only a review can find these problems.
3. **It can be measured.** Return values and system-call counts are numbers I can test, so every AI claim gets a clear "confirmed" or "refuted". That makes it possible to judge the reviewer, not just the code.

## 3. AI Prompt

This prompt was sent to a fresh Claude instance with no earlier context. The three source files were appended after it with line numbers, so the AI could cite exact lines. The complete text, code included, is in [`ai_review/PROMPT.txt`](https://github.com/ABDULLAH-AQ/holbertonschool-printf/blob/main/ai_review/PROMPT.txt).

```
You are a senior C systems programmer reviewing a student's implementation of printf, written for Holberton School. Constraints: C89 (gnu89), compiled with -Wall -Werror -Wextra -pedantic, Betty style, allowed functions only write, malloc, free, va_start, va_end, va_copy, va_arg.

Focus your review on ERROR HANDLING AND SYSTEM-CALL USAGE:
1. Are return values of write() checked and propagated correctly? What does _printf return when output fails?
2. How efficient is the use of system calls, and what would you change?
3. Any undefined behaviour, integer overflow, or edge cases (INT_MIN, NULL, lone '%')?

For each issue give: the file and line, why it is a problem, a concrete input that triggers it, and a suggested fix. Also list what the code does correctly. Do not rewrite the whole program.

Here is the code:

[main.h, _printf.c, print_functions.c, with line numbers]
```

## 4. Summary of AI Feedback

The AI's full reply is in [`ai_review/AI_RESPONSE.md`](https://github.com/ABDULLAH-AQ/holbertonschool-printf/blob/main/ai_review/AI_RESPONSE.md). In summary:

- **Main finding: output errors corrupt the return value instead of being reported.** `_putchar` correctly returns `-1` when `write()` fails. But `_printf` adds that `-1` to the running count, `print_string` ignores it, and the unknown-specifier path always returns `2`. As a result, `_printf` never returns `-1` for an output failure. It returns a wrong number, often a negative one that isn't `-1`.
- **It keeps writing after a failure,** instead of stopping at the first error.
- **Transient errors** (`EINTR`, `EAGAIN`) would be treated as fatal once errors are propagated. After switching to buffered output, partial writes would also need handling.
- **One `write()` per byte.** The AI recommended a 1024-byte buffer with a single flush routine, so that error checking lives in one place. It also noted that the specifier table is rebuilt on every `%` and could be `static const`.
- **Edge cases:**
  - A trailing `%` returns `-1` after output was already written.
  - Flag characters such as `"% "` are printed instead of rejected.
  - `count` can overflow (undefined behaviour) beyond `INT_MAX`.
  - `INT_MIN` doesn't apply yet, because there is no `%d`, with advice for when there is.
  - `%s` with `NULL`, and `%c` with `'\0'`, are both handled correctly.
- **What it said was correct:**
  - `NULL` format checked before `va_start`.
  - `va_end` on every exit path.
  - `va_list` passed by pointer.
  - `va_arg(*args, int)` for `%c`.
  - A clean dispatch table and header.
- **Priority order:** propagate errors, then add the buffer, then guard against overflow, then the smaller items.

## 5. Critical Evaluation

I tested every claim that could be tested.

### 5.1 Error propagation: confirmed, with exact numbers

The AI predicted that with stdout closed, `_printf("abc")` would return **-3** (three failed writes, each adding -1). I closed file descriptor 1 and ran it. The result was **-3**. Every other prediction in this section also matched:

- `_printf("abc")` returned **-3**, as predicted.
- `_printf("%s", ...)` returned the string's full length (10 for a 10-character string), as predicted. `print_string` ignores the write results entirely.
- `_printf("%r")` (an unknown specifier) returned **2**, as predicted. The value is hard-coded.
- `_printf("Hello\n")` returned **-6**.
- `_printf("ab%c", 'x')` returned **-3**.

The AI's most important insight is that my code fails in **two inconsistent ways**. Literal characters and `%c` make the count go *down* (by adding `-1`), while `%s` and unknown specifiers make it look like *success*. So the return value is not just wrong, it's unpredictable. A caller that checks `== -1` misses every one of these failures. A caller that checks `< 0` catches some of them and misses others. I hadn't noticed this, even though I wrote every line.

The proposed fix (stop at the first negative result, call `va_end`, return `-1`) is correct and minimal.

### 5.2 System calls: confirmed, and the most useful design advice

I counted `write()` calls by compiling `print_functions.c` with `write` renamed to a counting wrapper:

- `"Hello, World\n"` (13 characters): **13** `write()` calls
- A 4096-byte `%s`: **4096** `write()` calls

That matches the AI's claim of one system call per byte. Its fix is the most valuable idea in the review. A buffer doesn't just cut 4096 calls to about 5. It also **turns the scattered error handling from 5.1 into one check inside a flush function**, so one design fixes two problems.

Its `static const` suggestion for the specifier table is also correct. I compiled it under `-std=gnu89 -pedantic` to confirm it's valid C89.

There is one flaw in its example code. The flush loop checks `if (n < 0)`, but `write()` can also return `0`. With this loop, a return of `0` would repeat forever. A correct loop treats `n <= 0` as an error.

### 5.3 Edge cases: mostly confirmed, including subtle glibc details

- **Trailing `%`: confirmed.** `_printf("abc%")` prints `abc` and returns `-1`, the same as glibc 2.35. The AI pointed out a consequence I hadn't thought of: the output can't be taken back, so a caller that retries on `-1` would print `abc` twice.
- **Flags: confirmed, and a real mismatch.** My code prints `"% "` and returns 2. On glibc, `printf("% ")`, `printf("%+")` and `printf("%#")` all return **-1**, exactly as the AI said.
- **`%s` with `NULL`: confirmed, including a detail I didn't know.** The AI said glibc prints nothing (not `"(nu"`) for `%.3s` with `NULL`. I tested it on glibc: `printf("[%.3s]", NULL)` printed `[]`. That's a detail it would be easy to get wrong when implementing precision later.
- **`%c` with `'\0'`: confirmed.** It writes one NUL byte and counts 1, the same as glibc.
- **`INT_MIN`: handled honestly.** My prompt mentioned `INT_MIN`, but my code has no `%d`. The AI didn't invent a bug. It said the issue doesn't apply yet and gave advice for later. That's a good sign: it didn't let the prompt push it into a false finding.
- **Overflow of `count`: correct but impractical.** It's real undefined behaviour, but it needs over 2 GB of output from one call to trigger.

### 5.4 Where the AI was wrong

Both errors were about the operating system, not the code:

1. **SIGPIPE.** The AI said that if the reader of a pipe exits, "every one of those calls raises `SIGPIPE` / `EPIPE` again". I ran `_printf` into a pipe whose reader had already exited. The program was **killed on the first write** (exit status 141), and the line after `_printf` never ran. The default action of `SIGPIPE` is to end the process, so there is no "again". The claim is only true if the program ignores `SIGPIPE`, and the AI didn't mention that condition.
2. **`errno`.** The AI said the code "cannot tell these cases apart" because the allowed-function list "includes no `errno` access". But `errno` is not a function. It's a variable (a macro) from `<errno.h>`, and reading it calls nothing. The conclusion built on that claim is wrong.

There is also the loop bug from 5.2: example code that compiles, looks right, and hangs if `write()` returns 0.

### 5.5 What it didn't cover

The prompt focused the AI on error handling, and it stayed there. It didn't mention that the project expects `%d` and `%i`. It mentioned the missing `%d` only in passing, while discussing `INT_MIN`. It also didn't mention that my README is one line, or that there is no man page. That's expected, but it's a real lesson: **a narrow prompt gives a narrow review.**

### Scorecard

- **Claims about my code:** 11, all 11 correct (write errors, system calls, `static const`, trailing `%`, flags, NULL, NUL, `INT_MIN`, overflow)
- **Claims about the operating system and C library:** 2 wrong (SIGPIPE, `errno`). Its glibc claims were all correct.
- **Example code:** 1 bug (the flush loop hangs on a 0 return)

## 6. Reflection on AI as a Reviewer

**Strengths**

- **Tracing values through code.** Predicting `-3` required following a `-1` from `write()` through `_putchar` into `_printf`'s arithmetic. It also noticed that the failure *direction* differs by specifier, which is the kind of detail a human reviewer skims past.
- **Linking findings into a design.** The buffer solves the performance problem and the error-handling problem at the same time.
- **Knowing the reference implementation.** Its glibc details (`%.3s` with NULL, flags without a conversion character) were all correct when tested.
- **Restraint.** It didn't invent an `INT_MIN` bug just because the prompt mentioned one.

**Limitations**

- **It can't run code.** Every prediction was reasoning, not observation. It was right this time, but it can't tell you when it's wrong. Only a test can.
- **Its operating-system knowledge is shallow.** It knew the system calls but missed what the system actually does: SIGPIPE terminates the process. Inside the code, it was precise. At the boundary between code and kernel, it guessed.
- **Example code is not checked.** The flush loop looks textbook and contains an infinite loop.
- **Scope follows the prompt.** It reviewed what I asked about and said little about anything else.

**Risks specific to low-level C**

- **Wrong code fails silently in C.** In Python, a bad suggestion usually raises an exception. In C, the flush loop compiles without a warning and hangs only when `write()` returns 0, which is rare and hard to test.
- **Undefined behaviour passes tests.** For bugs like `count` overflow, "it compiled and ran" proves nothing. A reviewer's claim has to be checked against the standard, not just against one run.
- **Confident wording hides mistakes.** The SIGPIPE claim was written in the same confident tone as the correct `-3` prediction. Nothing in the text signals which claims are reliable.
- **It can replace understanding.** Copying the fixes without understanding `write()` and signals would give better code and the same gaps in knowledge.

## 7. Conclusion

Should AI be trusted to review systems code? **As a first reviewer, yes. As the final one, no.**

The results draw a clear line. On my code, the AI was 11 for 11, including exact predictions of strange return values I hadn't noticed myself. On the operating system around my code, it made two confident errors, and its example code had a bug that only shows up in rare conditions.

So my workflow from now on:

1. **Use AI to find hypotheses,** especially about error paths and data flow, where it is strong and people are careless.
2. **Turn every claim into a test.** I found the SIGPIPE error only because I ran it.
3. **Verify anything about the platform** (signals, libc, the kernel) on the real target. Never take the AI's word for it.
4. **Don't paste AI-written C without reading it,** because "compiles" and "correct" are far apart in C.

The review showed me bugs I couldn't see in my own code. The testing showed me which parts of the review I could trust. For systems code you need both.

---

*Repository, with the full prompt, the AI's raw reply and the test programs: https://github.com/ABDULLAH-AQ/holbertonschool-printf*
