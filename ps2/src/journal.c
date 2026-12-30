// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// What printf writes. The kit sends it through the I/O processor, like the reads: each line would wait for the one in progress, and
// forever if it never ends. It goes to the serial port of the main processor instead: PCSX2 shows it, and on a console nobody reads it.
#include "fichiers.h"
#include <kernel.h>
#include <sio.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static void sortir(const char *s, int fin)
{
    static int muet = -1;
    if (muet < 0)
        muet = console();
    if (muet)
        return;
    int seul = DIntr();     // whole lines, whichever thread they come from
    while (*s)
        sio_putc(*s++);
    if (fin)
        sio_putc('\n');
    if (seul)
        EIntr();
}

int __wrap_printf(const char *format, ...)
{
    char t[640];
    va_list l;
    va_start(l, format);
    int n = vsnprintf(t, sizeof t, format, l);
    va_end(l);
    sortir(t, 0);
    return n;
}

int __wrap_puts(const char *s)
{
    sortir(s, 1);
    return 1;
}

int __wrap_putchar(int c)
{
    sortir((char[2]){c}, 0);
    return c;
}
