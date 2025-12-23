/* resume.c - resume */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <stdio.h>

/*------------------------------------------------------------------------
 * resume  --  unsuspend a process, making it ready; return the priority
 *------------------------------------------------------------------------
 */
SYSCALL resume(int pid)
{
	STATWORD ps;    
	struct	pentry	*pptr;		/* pointer to proc. tab. entry	*/
	int	prio;			/* priority to return		*/

	disable(ps);

	// Corner case check
	// Check if pid is invalid or process is NOT in suspended state. If so, restore the interrupt state and return error code
	if (isbadpid(pid) || (pptr= &proctab[pid])->pstate!=PRSUSP) {
		restore(ps);
		return(SYSERR);
	}

	// Get the priority of the current process at pptr
	prio = pptr->pprio;

	
	ready(pid, RESCHYES);	// From ready.c
	restore(ps);
	return(prio);
}
