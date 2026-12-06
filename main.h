#ifndef MAIN_H
#define MAIN_H

#include <stdarg.h>
#include <stddef.h>

/**
 * struct specifier - links a conversion specifier to its print function
 * @spec: the conversion specifier character
 * @f: function that prints the matching argument
 */
typedef struct specifier
{
	char spec;
	int (*f)(va_list *args);
} spec_t;

int _printf(const char *format, ...);
int _putchar(char c);
int print_char(va_list *args);
int print_string(va_list *args);
int print_percent(va_list *args);

#endif /* MAIN_H */
