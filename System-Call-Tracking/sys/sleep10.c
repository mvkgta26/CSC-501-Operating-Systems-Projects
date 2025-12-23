/* sleep10.c - sleep10 */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <q.h>
#include <sleep.h>
#include <stdio.h>
#include "lab0.h"

/*------------------------------------------------------------------------
 * sleep10  --  delay the caller for a time specified in tenths of seconds
 *------------------------------------------------------------------------
 */
SYSCALL	sleep10(int n)
{
	//-------------------------- SYSCALL TRACE part START---------------------------
	unsigned long start_time = 0;
	unsigned long end_time = 0;
	unsigned long execution_time = 0;

	if (enable_sys_trace == 1)
	{
		process_stats_array[currpid].was_active_during_trace = 1;	// Flag the current process as active
		process_stats_array[currpid].syscall_freq[SLEEP10_INDEX]++;		// Count the sleep10 sys call occurrence
		start_time = ctr1000; 	// Get the start time for the current execution of the system call from the ctr1000 register
	}
	//-------------------------- SYSCALL TRACE part END---------------------------

	STATWORD ps;    
	if (n < 0  || clkruns==0) {
		//-------------------------- SYSCALL TRACE part START ---------------------------
		if (enable_sys_trace == 1)
		{
			end_time = ctr1000; 	// Get the end time for the current execution of the system call from the ctr1000 register
			execution_time = (end_time - start_time);
			process_stats_array[currpid].avg_execution_time[SLEEP10_INDEX] += execution_time;	// Accumulate the current execution time to the process_stats_array[currpid].avg_execution_time[SLEEP10_INDEX]
		}
		//-------------------------- SYSCALL TRACE part END ---------------------------
	         return(SYSERR);
	}
	disable(ps);
	if (n == 0) {		/* sleep10(0) -> end time slice */
	        ;
	} else {
		insertd(currpid,clockq,n*100);
		slnempty = TRUE;
		sltop = &q[q[clockq].qnext].qkey;
		proctab[currpid].pstate = PRSLEEP;
	}
	resched();
        restore(ps);

	//-------------------------- SYSCALL TRACE part START ---------------------------
	if (enable_sys_trace == 1)
	{
		end_time = ctr1000; 	// Get the end time for the current execution of the system call from the ctr1000 register
		execution_time = (end_time - start_time);
		process_stats_array[currpid].avg_execution_time[SLEEP10_INDEX] += execution_time;	// Accumulate the current execution time to the process_stats_array[currpid].avg_execution_time[SLEEP10_INDEX]
	}
	//-------------------------- SYSCALL TRACE part END ---------------------------

	return(OK);
}
