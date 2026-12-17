#include <stdio.h>
#include <unistd.h>
#include "main.h"

/* Run as: ./sigpipe | true  -- checks whether writes continue after EPIPE */
int main(void)
{
	sleep(1);
	_printf("abcdef");
	fprintf(stderr, "still alive after _printf\n");
	return (0);
}
