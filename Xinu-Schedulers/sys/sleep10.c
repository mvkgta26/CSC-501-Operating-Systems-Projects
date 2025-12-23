/* sleep10.c - sleep10 */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <q.h>
#include <sleep.h>
#include <stdio.h>

#include "sched.h"

/*------------------------------------------------------------------------
 * sleep10  --  delay the caller for a time specified in tenths of seconds
 *------------------------------------------------------------------------
 */
SYSCALL	sleep10(int n)
{
	STATWORD ps;    
	if (n < 0  || clkruns==0)
	         return(SYSERR);
	
	disable(ps);
	
	// If n=0 : YIELD: no actual sleep time, the current process in which sleep is called, just yields to another process (resched()) immediately
	// The current process is still in ready, not put in PRSLEEP mode. 
	if (n == 0) 
	{		/* sleep10(0) -> end time slice */
	        ;
	}

	else // Actual sleep logic
	{

		insertd(currpid, clockq, n*100);	// Insert into sleep que and logistics for sleep queue. 
		slnempty = TRUE;
		sltop = &q[q[clockq].qnext].qkey;
		proctab[currpid].pstate = PRSLEEP;	// Put current process to sleep.
	}

	resched();
	restore(ps);
	
	return(OK);
}
