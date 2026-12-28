#include <errno.h>
#include <stddef.h>
#include <stdint.h>

#include "heap.h"

// Kept free of heap for the stack, which grows down from the end of the RAM
#define STACK_RESERVE 3072
#define PAINT 0xa5

extern char _end[], _eusrstack[];

static char *heap_top = _end;

// malloc() gets its memory here. Failing early leaves the stack its reserve,
// instead of letting the two grow into each other.
void *_sbrk(ptrdiff_t incr)
{
	if ((uintptr_t)heap_top + incr > (uintptr_t)_eusrstack - STACK_RESERVE) {
		errno = ENOMEM;
		return (void *)-1;
	}
	char *prev = heap_top;
	heap_top += incr;
	return prev;
}

void ram_paint(void)
{
	char *sp = __builtin_frame_address(0);
	for (char *p = heap_top; p < sp - 64; p++)
		*p = PAINT;
}

uint32_t ram_headroom(void)
{
	char *p = heap_top;
	while (p < _eusrstack && *p == PAINT)
		p++;
	return p - heap_top;
}
