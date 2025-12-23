/* resched.c  -  resched */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <q.h>
#include "sched.h"

unsigned long currSP;	/* REAL sp of current process */
extern int ctxsw(int, int, int, int);
/*-----------------------------------------------------------------------
 * resched  --  reschedule processor to highest priority ready process
 *
 * Notes:	Upon entry, currpid gives current process id.
 *		Proctab[currpid].pstate gives correct NEXT state for
 *			current process if other than PRREADY.
 *------------------------------------------------------------------------
 */
int resched()
{
	/*
		This function is the main scheduler that decides which process to run next.
	*/

	if (sched_class == EXPDISTSCHED)
	{
		int ret_val = exp_sched();
		return ret_val;
	}

	else if (sched_class == LINUXSCHED)
	{
		int ret_val = core_linux_scheduler();
		return ret_val;
	}

	else if (sched_class == DEFAULTSCHEDULER)
	{

		/*
			>> Check if switch needed - If current process has higher priority than any waiting process, keep running it
			>> Demote current process - If switching is needed, put current process back in ready queue
			>> Pick next process - Get highest priority process from ready queue and mark it as running
			>> Switch contexts - Use ctxsw() to actually switch the CPU from old process to new process

			The CPU switches from one process to another based on priority, 
			implementing priority-based scheduling with optional time-slicing.
		*/


		register struct	pentry	*optr;	/* pointer to old process entry */
		register struct	pentry	*nptr;	/* pointer to new process entry */

		/* no switch needed if current process priority higher than next*/

		// rdyhead and rdytail are pointers to the front and the back of the ready-queue 'q' from q.h. The same queue is used in insert.c
		// lastkey() is a macro function is from q.h. 
		// lastkey(rdytail) returns the priority of the last element in the ready queue. (Basically the highert priority number)
		
		// PRCURR means process is currently running
		// Check if current process is running.
		// Check if the process with the highest priority rank, has lower rank than this process. That is,  running process has higher rank than any other rank in the queue
		if ( ( (optr = &proctab[currpid])->pstate == PRCURR) &&
			(lastkey(rdytail) < optr->pprio)) 
		{
			return(OK);
		}
		
		/* force context switch */


		// Pause the currently running process ad put it back in ready queue
		// If process is currently in running state, demote it to ready state, and insert it back into the ready-queue at the appropriate position based on priority
		// PRCURR is currently running state
		if (optr->pstate == PRCURR) 
		{
			optr->pstate = PRREADY;
			insert(currpid,rdyhead,optr->pprio);	// Put the current process in the ready queue
		}

		/* ****** Remove highest priority process at back of ready list, and store it in nptr. Mark this nptr process as running. *********/
		// **** Basically the highest priority process is moved from ready-state to currently running state
		// getlast(rdytail) removes the highest priority rank process from the ready queue. getlast() defined in sys/getitem.c. It is a queue helper function
		// This highest priority process is stored in currpid
		// The pointer to the entry of this currpid process from the proctab[] , and is stored in nptr
		nptr = &proctab[ (currpid = getlast(rdytail)) ];
		nptr->pstate = PRCURR;		/* mark it currently running	*/

		// The below code gets executed only when RTCLOCK is set. Set preempt time
		#ifdef	RTCLOCK
			preempt = QUANTUM;		/* reset preemption counter	*/ // Round robin time sliced scheduling  // The preempt variable is used in clkint.S and ssclock.c
		#endif
		
		// CONTEXT SWITCH: From old process optr to new process nptr . Defined in sys/ctxsw.S (HAVE NOT READ). 
		// Also clkint.S. resched() is called again when time quantum runs out. 
		ctxsw((int)&optr->pesp, (int)optr->pirmask, (int)&nptr->pesp, (int)nptr->pirmask);
		
		/* The OLD process returns here when resumed. */
		return OK;
	}

	return OK;
}
