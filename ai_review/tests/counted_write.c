#include <unistd.h>

int n_writes = 0;

/* Wraps write() so the number of system calls can be counted */
ssize_t counted_write(int fd, const void *buf, size_t n)
{
	n_writes++;
	return (write(fd, buf, n));
}
