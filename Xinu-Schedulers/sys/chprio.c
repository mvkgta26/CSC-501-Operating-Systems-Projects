/* chprio.c - chprio */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <q.h>
#include <stdio.h>

/*------------------------------------------------------------------------
 * chprio  --  change the scheduling priority of a process
 *------------------------------------------------------------------------
 */
SYSCALL chprio(int pid, int newprio)
{
	/*
		Set the process-entry at proctab[pid] -> pprio = newprio 
	*/
	STATWORD ps;    
	struct	pentry	*pptr;

	disable(ps);	// Disable interrupts

	// CORNER CASE CHECK: If fails, restore interrupt state and return error code
	// isbadpid() is a macro function that checks if pid does NOT follow 0<=pid<=NPROC
	// Make sure that the pid is not FREE. PRFREE means the process slot is unused/available - no process exists with that PID.
	if (isbadpid(pid) || newprio<=0 ||
	    (pptr = &proctab[pid])->pstate == PRFREE) 
	{ 
		// Restore the interrupt state and return error code
		restore(ps);	
		return(SYSERR);	
	}

	// Assign the new priority to the process at pptr
	pptr->pprio = newprio;
	
	restore(ps);	// Restore interrupt state
	return(newprio);
}
