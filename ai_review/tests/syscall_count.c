#include <stdio.h>
#include <string.h>
#include "main.h"

extern int n_writes;

/* Counts write() calls made by _printf (build with -Dwrite=counted_write) */
int main(void)
{
	char big[4097];
	int len, before;

	len = _printf("Hello, World\n");
	fprintf(stderr, "\"Hello, World\\n\": %d chars, %d write calls\n", len, n_writes);
	memset(big, 'a', 4096);
	big[4096] = '\0';
	before = n_writes;
	len = _printf("%s", big);
	fprintf(stderr, "4096-byte %%s: %d chars, %d write calls\n", len, n_writes - before);
	return (0);
}
