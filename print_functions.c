#include <unistd.h>
#include "main.h"

/**
 * _putchar - writes the character c to stdout
 * @c: the character to print
 *
 * Return: 1 on success, -1 on error
 */
int _putchar(char c)
{
	return (write(1, &c, 1));
}

/**
 * print_char - prints a character argument
 * @args: pointer to the list of arguments
 *
 * Return: number of characters printed
 */
int print_char(va_list *args)
{
	char c = (char)va_arg(*args, int);

	return (_putchar(c));
}

/**
 * print_string - prints a string argument
 * @args: pointer to the list of arguments
 *
 * Return: number of characters printed
 */
int print_string(va_list *args)
{
	char *s = va_arg(*args, char *);
	int count = 0;

	if (s == NULL)
		s = "(null)";

	while (s[count] != '\0')
	{
		_putchar(s[count]);
		count++;
	}

	return (count);
}

/**
 * print_percent - prints a percent sign
 * @args: pointer to the list of arguments (unused)
 *
 * Return: number of characters printed
 */
int print_percent(va_list *args)
{
	(void)args;

	return (_putchar('%'));
}
