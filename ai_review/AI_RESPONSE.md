# Code Review: `_printf`, focused on error handling and system-call usage

Reviewer scope: `main.h`, `_printf.c`, `print_functions.c`. The constraints are C89/gnu89 with `-Wall -Werror -Wextra -pedantic`, Betty style, and only `write`, `malloc`, `free` and the `va_*` macros allowed.

---

## Summary

The control flow is clean and the specifier dispatch table is a sound design. **Error handling is the weak point.** The code does call `write()`, and `_putchar` passes its `-1` back up, but every caller either adds that `-1` to the running total or ignores it. As a result, **`_printf` never returns `-1` because of an output failure**. Instead it returns a wrong count, sometimes a negative one that looks like a normal value. The second major issue is efficiency. The code makes **one `write(2)` system call per output byte**, which is the most expensive way to produce output.

---

## 1. Are `write()` return values checked and propagated?

### Issue 1.1: The `-1` from `_putchar` is added to the count instead of stopping the call
- **Where:** `_printf.c`, line 50 (`count += _putchar(format[i]);`) and line 59 (`count += handle_spec(...)`).
- **Problem:** `_putchar` returns `-1` when `write` fails. Adding that to `count` lowers the total by one and printing continues. The caller cannot tell a failure apart from a short success. `printf(3)` stops and returns a negative value at the first output error.
- **Trigger:** Point stdout at a device that rejects writes:
  ```c
  _printf("abc");          /* run as: ./a.out > /dev/full   (ENOSPC) */
                           /* or:      ./a.out >&-          (EBADF)  */
  ```
  Each of the three `write` calls fails, so `count` = −1 + −1 + −1 = **−3**. The function returns −3, which is neither the documented `-1` nor a valid character count. With a longer format string the result can be any negative number. If writes fail partway through, it can even be a believable positive number.
- **Fix:** Treat any negative helper result as fatal. Clean up and return `-1` straight away:
  ```c
  n = _putchar(format[i]);
  if (n < 0)
  {
      va_end(args);
      return (-1);
  }
  count += n;
  ```
  Apply the same check to the `handle_spec` result at line 59.

### Issue 1.2: `print_string` ignores every `write` result
- **Where:** `print_functions.c`, line 44 (`_putchar(s[count]);`) and line 48 (`return (count);`).
- **Problem:** The return value of `_putchar` is thrown away. `count` here is the string's length, not the number of bytes actually written. The function reports success even when nothing reached the output.
- **Trigger:** `_printf("%s", "hello")` with stdout closed returns **5**, and 0 bytes are written.
- **Fix:** Check each write. If one fails, return `-1` so that `_printf` can apply the rule from Issue 1.1:
  ```c
  if (_putchar(s[count]) < 0)
      return (-1);
  ```

### Issue 1.3: The unknown-specifier path hard-codes a return value of 2
- **Where:** `_printf.c`, lines 26–28.
- **Problem:** Both `_putchar` calls ignore their results, and the function returns the constant `2`. Failures on this path are never reported.
- **Trigger:** `_printf("%r")` with stdout at `/dev/full` returns **2**, and nothing is written.
- **Fix:**
  ```c
  if (_putchar('%') < 0 || _putchar(c) < 0)
      return (-1);
  return (2);
  ```

### Issue 1.4: Transient errors are treated the same as fatal ones
- **Where:** `print_functions.c`, line 12.
- **Problem:** `write` can fail with `EINTR` (a signal arrived before any data was transferred) or with `EAGAIN` (stdout is non-blocking, for example a pipe or tty set to `O_NONBLOCK`). These are not real output failures. Once Issues 1.1–1.3 are fixed, they would make `_printf` return `-1` for a condition that would succeed on retry. The allowed-function list includes no `errno` access, so the code cannot tell these cases apart. That limitation is acceptable, but it should be written down in a comment.
- **Note:** With 1-byte writes a *partial* write is impossible: the result is always 1 or −1. **Partial writes become a real issue as soon as you switch to buffered output (Section 2).** The flush routine must then loop until all bytes are written:
  ```c
  while (off < len)
  {
      n = write(1, buf + off, len - off);
      if (n < 0)
          return (-1);
      off += n;
  }
  ```

### Issue 1.5: Writing continues after a failure
- **Where:** The loop in `_printf.c` at lines 46–60.
- **Problem:** Even setting the count aside, the loop keeps calling `write` after a failure, which wastes system calls. If stdout is a pipe whose reader has exited, every one of those calls raises `SIGPIPE` / `EPIPE` again. The fix in Issue 1.1 (return at the first failure) solves this too.

---

## 2. Efficiency of system-call usage

### Issue 2.1: One `write(2)` per byte
- **Where:** `print_functions.c`, line 12, which is reached for every character from lines 50, 44, 25, 26–27 and 61.
- **Problem:** Each `write` is a full user-to-kernel transition plus a trip through the VFS layer. Most of that cost is fixed overhead per call, not per byte. Printing an *N*-byte result costs *N* system calls.
- **Trigger:**
  ```c
  _printf("%s\n", s);   /* s is a 1000-character string */
  ```
  This makes 1001 `write` calls. With buffering it would be 1. `strace -c ./a.out` makes the difference obvious. On a pipe or a terminal each call can also wake the reader separately.
- **Fix:** Collect output in a local buffer and flush it when the buffer is full and once at the end. This keeps the system-call count at about ⌈N/1024⌉ + 1. A small structure is enough:
  ```c
  typedef struct out
  {
      char buf[1024];
      int len;     /* bytes currently buffered */
      int total;   /* bytes emitted so far     */
      int err;     /* sticky error flag        */
  } out_t;
  ```
  Pass `out_t *` to the print functions in place of calling `_putchar`. Use a `flush` helper with the loop from Issue 1.4, and make `_printf` return `-1` if `err` is set after the final flush. This also simplifies error handling, because there is only one place that calls `write` and needs checking.
- **Trade-off:** Buffered output is not visible until `_printf` returns. That is acceptable for a `printf`-style function, which writes its whole result per call. However, mixing `_printf` with the real stdio `printf` in the same program can still reorder output, because stdio has its own buffer. That reordering already happens today.

### Issue 2.2 (minor): The specifier table is rebuilt on every call
- **Where:** `_printf.c`, lines 12–17.
- **Problem:** `specs[]` has automatic storage, so the array is initialised on the stack every time `handle_spec` runs, which means once per `%` directive. The cost is small, but it is avoidable.
- **Fix:** Declare it `static const spec_t specs[] = { ... };`. This is valid C89, because function designators and character constants are constant expressions.

---

## 3. Undefined behaviour, overflow and edge cases

### Issue 3.1: A trailing lone `%` returns -1 after output has already been written
- **Where:** `_printf.c`, lines 53–58.
- **Behaviour:** `_printf("abc%")` writes `abc` and then returns `-1`. Returning `-1` matches glibc and the project checker. The problem is that because output is unbuffered, the bytes **have already been written** even though the call reports failure. A caller that retries on `-1` will print `abc` twice.
- **Fix:** With the buffer from Issue 2.1 you can discard buffered output when this error occurs (set `len = 0` without flushing), or at least document the behaviour.

### Issue 3.2: Flag characters followed by end of string are mishandled
- **Where:** `_printf.c`, lines 26–28.
- **Trigger:** `_printf("% ")` prints `"% "` and returns 2. glibc reads the space as a flag, finds no conversion character, and returns `-1`. Similar strings such as `"%+"` and `"%#"` are also treated as unknown specifiers. This is only a mismatch with the reference implementation, not undefined behaviour. Once flag parsing is added, it needs the same end-of-string check as line 54.

### Issue 3.3: Signed overflow in `count`
- **Where:** `_printf.c` line 40 (`int count`) and `print_functions.c` line 37 (`int count` used to index `s[count]`).
- **Problem:** Signed `int` overflow is undefined behaviour. In `print_string`, `count++` on a string longer than `INT_MAX` bytes overflows, and `s[count]` then reads at an undefined index. In `_printf`, adding results from several large arguments can overflow `count` even if each argument fits.
- **Trigger:** `_printf("%s%s", big, big)` where each `big` holds about 1.2 × 10⁹ characters. The combined count exceeds `INT_MAX` (2 147 483 647).
- **Fix:** Check before adding: `if (n > INT_MAX - count) return (-1);`. glibc does the same and sets `EOVERFLOW`. You need `<limits.h>`, which is a header, not a function, so it is allowed. In `print_string`, use a `size_t` or `long` index internally and still apply the `INT_MAX` check to the return value.

### Issue 3.4: `INT_MIN` does not apply yet
The current code supports only `%c`, `%s` and `%%`, so no integer conversion exists that could fail on `INT_MIN`. When `%d`/`%i` is added, **do not negate a signed `int`**, because `-INT_MIN` is undefined behaviour. Convert to unsigned first:
```c
unsigned int u = (n < 0) ? 0u - (unsigned int)n : (unsigned int)n;
```

### Issue 3.5: `%s` with `NULL`
- **Where:** `print_functions.c`, lines 39–40.
- **Behaviour:** The function substitutes `"(null)"`, which matches glibc's output for plain `%s`. Strictly speaking, passing `NULL` for `%s` is undefined behaviour in ISO C, so this is a defensive extension rather than required behaviour. That is fine, but the comment should say so. (glibc prints nothing, not a truncated `"(nu"`, for `%.3s` with `NULL`. Keep that in mind when precision is added.)

### Issue 3.6: `%c` with `'\0'`
`_printf("%c", '\0')` writes one NUL byte and returns 1. This is **correct** and matches glibc. It is noted here so nobody "fixes" it later.

---

## What the code does correctly

1. **`format == NULL` returns `-1`** (`_printf.c`, lines 42–43) before `va_start` is called, so `va_end` is not needed on that path.
2. **`va_end` is called on every exit path** after `va_start`, including the early return for a lone `%` (line 56).
3. **`va_list` is passed by pointer** (`va_list *args`). This is the portable choice. Passing `va_list` by value and then using it again in the caller is undefined behaviour on ABIs where `va_list` is an array type, such as x86-64 System V.
4. **`%c` uses `va_arg(*args, int)`** and does not use `va_arg(..., char)`. This respects default argument promotion. Using `char` here would be undefined behaviour.
5. **`_putchar` passes the `write` result through** without changing it. The error information exists at the lowest level. It is simply lost by the callers (Section 1).
6. **The dispatch table plus sentinel** keeps `_printf` short, keeps functions under Betty's 40-line limit, and makes adding specifiers easy.
7. **Unknown specifiers are printed literally** (`%r` prints `%r`), which matches glibc.
8. **The header is self-contained.** `stdarg.h` and `stddef.h` are included and the include guard is correct. `unistd.h` is limited to the one file that calls `write`.

---

## Priority order for fixes

| # | Fix | Severity |
|---|-----|----------|
| 1 | Stop and return `-1` when any helper returns a negative value (Issues 1.1–1.3, 1.5) | **High**: the return value is wrong whenever output fails |
| 2 | Buffered output with a single checked `flush` that loops on partial writes (Issues 2.1, 1.4) | **High**: about N× fewer system calls and one error path to check |
| 3 | Overflow guard on `count` (Issue 3.3) | Medium: undefined behaviour, only on very large output |
| 4 | Discard the buffer on a trailing lone `%` (Issue 3.1) | Low |
| 5 | `static const` specifier table (Issue 2.2) | Low |
| 6 | Prepare for `INT_MIN` and flag parsing (Issues 3.2, 3.4) | Do this before extending the format support |
