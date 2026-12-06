#include "main.h"

/**
 * handle_spec - prints the argument matching a conversion specifier
 * @c: the conversion specifier character
 * @args: pointer to the list of arguments
 *
 * Return: number of characters printed
 */
static int handle_spec(char c, va_list *args)
{
	spec_t specs[] = {
		{'c', print_char},
		{'s', print_string},
		{'%', print_percent},
		{'\0', NULL}
	};
	int i;

	for (i = 0; specs[i].spec != '\0'; i++)
	{
		if (specs[i].spec == c)
			return (specs[i].f(args));
	}

	_putchar('%');
	_putchar(c);
	return (2);
}

/**
 * _printf - produces output according to a format
 * @format: character string containing zero or more directives
 *
 * Return: number of characters printed, or -1 on error
 */
int _printf(const char *format, ...)
{
	va_list args;
	int i, count = 0;

	if (format == NULL)
		return (-1);

	va_start(args, format);
	for (i = 0; format[i] != '\0'; i++)
	{
		if (format[i] != '%')
		{
			count += _putchar(format[i]);
			continue;
		}
		i++;
		if (format[i] == '\0')
		{
			va_end(args);
			return (-1);
		}
		count += handle_spec(format[i], &args);
	}
	va_end(args);

	return (count);
}
