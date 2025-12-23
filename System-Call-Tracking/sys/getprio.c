/* getprio.c - getprio */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <stdio.h>
#include "lab0.h"

/*------------------------------------------------------------------------
 * getprio -- return the scheduling priority of a given process
 *------------------------------------------------------------------------
 */
SYSCALL getprio(int pid)
{
	//-------------------------- SYSCALL TRACE part START---------------------------
	unsigned long start_time = 0;
	unsigned long end_time = 0;
	unsigned long execution_time = 0;

	if (enable_sys_trace == 1)
	{
		process_stats_array[currpid].was_active_during_trace = 1;	// Flag the current process as active
		process_stats_array[currpid].syscall_freq[GETPRIO_INDEX]++;		// Count the getprio sys call occurrence
		start_time = ctr1000; 	// Get the start time for the current execution of the system call from the ctr1000 register
	}
	//-------------------------- SYSCALL TRACE part END---------------------------

	STATWORD ps;    
	struct	pentry	*pptr;

	disable(ps);
	if (isbadpid(pid) || (pptr = &proctab[pid])->pstate == PRFREE) {
		restore(ps);
		//-------------------------- SYSCALL TRACE part START ---------------------------
		if (enable_sys_trace == 1)
		{
			end_time = ctr1000; 	// Get the end time for the current execution of the system call from the ctr1000 register
			execution_time = (end_time - start_time);
			process_stats_array[currpid].avg_execution_time[GETPRIO_INDEX] += execution_time;	// Accumulate the current execution time to the process_stats_array[currpid].avg_execution_time[GETPRIO_INDEX]
		}
		//-------------------------- SYSCALL TRACE part END ---------------------------
		return(SYSERR);
	}
	int result = pptr->pprio;
	restore(ps);

	//-------------------------- SYSCALL TRACE part START ---------------------------
	if (enable_sys_trace == 1)
	{
		end_time = ctr1000; 	// Get the end time for the current execution of the system call from the ctr1000 register
		execution_time = (end_time - start_time);
		process_stats_array[currpid].avg_execution_time[GETPRIO_INDEX] += execution_time;	// Accumulate the current execution time to the process_stats_array[currpid].avg_execution_time[GETPRIO_INDEX]
	}
	//-------------------------- SYSCALL TRACE part END ---------------------------

	return(result);
}
