/*
 * syscalls.c - minimal newlib(-nano) system calls
 *
 * stdout/stderr go to the LPUART1 console (console_putc in main.c).
 * There is no file system: everything else is a stub.
 */
#include <sys/stat.h>

void console_putc(int ch);

int _write(int fd, const char *buf, int len)
{
    (void)fd;
    for (int i = 0; i < len; i++) { console_putc(buf[i]); }
    return len;
}

int _close(int fd)                  { (void)fd; return -1; }
int _read(int fd, char *b, int n)   { (void)fd; (void)b; (void)n; return 0; }
int _lseek(int fd, int o, int w)    { (void)fd; (void)o; (void)w; return 0; }
int _isatty(int fd)                 { (void)fd; return 1; }
int _fstat(int fd, struct stat *st) { (void)fd; st->st_mode = S_IFCHR; return 0; }
