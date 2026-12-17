# AI review: files

| File | What it is |
|------|------------|
| `PROMPT.txt` | The exact prompt sent to the AI reviewer, including the source code with line numbers |
| `AI_RESPONSE.md` | The AI's full reply, unedited |
| `tests/` | Programs used to check each AI claim (see below) |

**Reviewer:** a fresh Claude instance with no prior context. Before the prompt, it was given one extra instruction: answer directly in text without tools, because the reply would be published as-is.

## Reproducing the checks

Run these from the repository root.

```sh
# Write-error propagation (claims 1.1-1.3): closes stdout, then calls _printf
gcc -I. ai_review/tests/write_errors.c *.c -o /tmp/we && /tmp/we

# write() call count (claim 2.1): renames write() in print_functions.c to a counting wrapper
gcc -I. -Dwrite=counted_write -w -c print_functions.c -o /tmp/pf.o
gcc -I. ai_review/tests/syscall_count.c ai_review/tests/counted_write.c /tmp/pf.o _printf.c -o /tmp/sc && /tmp/sc > /dev/null

# SIGPIPE behaviour (claim 1.5): the reader exits before _printf writes
gcc -I. ai_review/tests/sigpipe.c *.c -o /tmp/sp && /tmp/sp | true; echo "exit status: ${PIPESTATUS[0]}"

# Edge cases (claims 3.1, 3.2, 3.5, 3.6)
gcc -I. -w ai_review/tests/edge_cases.c *.c -o /tmp/ec && /tmp/ec | cat -v

# glibc reference behaviour (claims 3.2, 3.5, 3.6), run on Linux / glibc
gcc -w ai_review/tests/glibc_reference.c -o /tmp/g && /tmp/g | cat -v
```

## Results

| Test | Result |
|------|--------|
| Closed stdout: `"abc"`, `"Hello\n"`, `%s` of `"abcdefghij"`, `%y`, `ab%c` | returns -3, -6, 10, 2, -3 (should be -1) |
| `write()` calls for `"Hello, World\n"` / a 4096-byte `%s` | 13 / 4096 |
| `_printf` writing to a pipe whose reader has exited | killed by SIGPIPE on the first write (exit 141) |
| `[%s]` NULL / `[%c]` NUL / `[%r]` / `[% ]` / `abc%` | `[(null)]` 8 / 3 / `[%r]` 4 / `[% ]` 4 / prints `abc`, returns -1 |
| glibc 2.35: `% ` / `%+` / `%#` | -1 / -1 / -1 |
| glibc 2.35: `[%.3s]` NULL / `[%s]` NULL / `%c` 0 / `%r` | `[]` 2 / `[(null)]` 8 / 1 / `%r` 2 |
| `static const spec_t specs[]` | compiles with `-Wall -Werror -Wextra -pedantic -std=gnu89` |
