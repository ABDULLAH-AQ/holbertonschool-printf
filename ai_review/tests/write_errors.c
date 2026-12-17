#include <stdio.h>
#include <unistd.h>
#include "main.h"

/* Closes stdout, then shows what _printf returns when every write() fails */
int main(void)
{
	int r[6];

	close(1);
	r[0] = _printf("Hello\n");
	r[1] = _printf("%s", "abcdefghij");
	r[2] = _printf("%c", 'x');
	r[3] = _printf("%%");
	r[4] = _printf("%y");
	r[5] = _printf("ab%c", 'x');
	fprintf(stderr, "Hello\\n=%d  %%s=%d  %%c=%d  %%%%=%d  %%y=%d  ab%%c=%d\n",
		r[0], r[1], r[2], r[3], r[4], r[5]);
	return (0);
}
