#include <stdio.h>
#include <limits.h>
#include "main.h"

/* Edge cases: NULL string, NUL char, unknown specifiers, %d, lone % */
int main(void)
{
	int r;

	r = _printf("[%s]", (char *)NULL); printf(" -> %d\n", r); fflush(stdout);
	r = _printf("[%c]", '\0'); printf(" -> %d\n", r); fflush(stdout);
	r = _printf("[%r]"); printf(" -> %d\n", r); fflush(stdout);
	r = _printf("[%d %i]", 42, INT_MIN); printf(" -> %d\n", r); fflush(stdout);
	r = _printf("[%5s]", "ab"); printf(" -> %d\n", r); fflush(stdout);
	r = _printf("[% ]"); printf(" -> %d\n", r); fflush(stdout);
	r = _printf("abc%"); printf(" -> %d\n", r); fflush(stdout);
	r = _printf(NULL); printf("NULL -> %d\n", r);
	return (0);
}
