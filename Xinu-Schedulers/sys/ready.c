/* ready.c - ready */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <q.h>

/*------------------------------------------------------------------------
 * ready  --  make a process eligible for CPU service
 *------------------------------------------------------------------------
 */
int ready(int pid, int resch)
{
	register struct	pentry	*pptr;

	// Corner case check
	if (isbadpid(pid))
		return(SYSERR);

	pptr = &proctab[pid];
	pptr->pstate = PRREADY;		// Set the process at pptr state as PRREADY

	// Function from sys/insert.c and q.h
	// Add process pid to the ready queue based on its priority
	// rdyhead : pointer to the header of the ready queue. (It is implemented as a doubly linked list)
	// Processes are inserted in priority order level. Lower priority number goes front of the queue.
	insert(pid,rdyhead,pptr->pprio);
	
	// if resch argument is set, call resched() from sys/resched.c
	if (resch)
		resched();

	return(OK);
}
