#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <stdio.h>

long int zfunction(long int param)
{
	param = param & 0xfffff00f;		// Step-1: Clear out the bits from 20 to 27 from the left
	param = param << 8;				// Step-2: Bitwise shift left of 1 byte length
	param = param | 0x000000ff;		// Step-3: Fill right most byte with 1s
	
	// kprintf("Output: %x", param);

	return param;
}