/* vgetmem.c - vgetmem */

#include <conf.h>
#include <kernel.h>
#include <mem.h>
#include <proc.h>
#include <paging.h>

extern struct pentry proctab[];
/*------------------------------------------------------------------------
 * vgetmem - allocate virtual heap storage, returning lowest WORD address. The block should have at least nbytes free memory
 * Return address to the virtual memory block that has nbytes free
 *------------------------------------------------------------------------
 */
WORD	*vgetmem(nbytes)		// WORD is just int typedef, defined in kernel.h. Basically natural word size of the machine (32 / 64 bits)
	unsigned nbytes;
{

	STATWORD ps;    
	struct	mblock	*p, *q, *leftover;

	disable(ps);

	// Get current process
	struct pentry *proc = &proctab[currpid];

	// Corner Case: Check if nbytes requested is 0. And check if vmemlist is not empty
	if (nbytes==0 || proc->vmemlist == NULL || proc->vmemlist->mnext == NULL)
	{
		restore(ps);
		return SYSERR;
	}

	nbytes = (unsigned int) roundmb(nbytes);	// Rounds up memory sizes to the nearest 8-byte boundary. For example, 1000 is rounded off to 1008
	
	// 2 pointers. q current node, p points to the next node
	for (q = proc->vmemlist, p = proc->vmemlist->mnext;   // <-- FIXED: start q from header node
	     p != (struct mblock *) NULL ;		// End of linked list is NULL
	     q = p, p = p->mnext)	// Update pointers. q is old p. p points to the next node
		
		 // Check if block is exactly the same size as nbytes. If so, choose it and remove it from the linked list
		if ( p->mlen == nbytes ) 
		{
			// Exact fit
			q->mnext = p->mnext;      // <-- FIXED: never modify proc->vmemlist directly
			restore(ps);
			return( (WORD *)p );
		}

		// If the block size is greater than nbytes. Choose this block.
		// This code splits a large free block into an allocated portion and a leftover portion, keeping the leftover in the free list for future allocations.
		else if ( p->mlen > nbytes ) 
		{
			// Create leftover node
			leftover = (struct mblock *)( (unsigned)p + nbytes );	// Move the leftover pointer over the nbytes in the block // p points to the start of the free block. calculates the address after the allocated portion.
			leftover->mnext = p->mnext;		
			leftover->mlen = p->mlen - nbytes;	// Remove nbytes from the block, update the new length of the leftover block
			
			// If p is the first node in the linked list vmemlist[]
			// Make vmemlist->mnext the first node (do NOT overwrite vmemlist itself)
			q->mnext = leftover;        // <-- FIXED: maintain header correctly
			
			restore(ps);
			return( (WORD *)p );
		}

	restore(ps);
	return SYSERR;
}
