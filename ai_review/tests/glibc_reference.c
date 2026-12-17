#include <stdio.h>
int main(void)
{
	int r;
	char *n = NULL;

	r = printf("% "); fflush(stdout); fprintf(stderr, "| printf(\"%% \") = %d\n", r);
	r = printf("%+"); fflush(stdout); fprintf(stderr, "| printf(\"%%+\") = %d\n", r);
	r = printf("%#"); fflush(stdout); fprintf(stderr, "| printf(\"%%#\") = %d\n", r);
	r = printf("[%.3s]", n); fflush(stdout); fprintf(stderr, "| printf(\"[%%.3s]\", NULL) = %d\n", r);
	r = printf("[%s]", n); fflush(stdout); fprintf(stderr, "| printf(\"[%%s]\", NULL) = %d\n", r);
	r = printf("%c", 0); fflush(stdout); fprintf(stderr, "| printf(\"%%c\", 0) = %d\n", r);
	r = printf("%r"); fflush(stdout); fprintf(stderr, "| printf(\"%%r\") = %d\n", r);
	return (0);
}
