/* scount.c - scount */

#include <conf.h>
#include <kernel.h>
#include <sem.h>
#include "lab0.h"

/*------------------------------------------------------------------------
 *  scount  --  return a semaphore count
 *------------------------------------------------------------------------
 */
SYSCALL scount(int sem)
{
	//-------------------------- SYSCALL TRACE part START---------------------------
	unsigned long start_time = 0;
	unsigned long end_time = 0;
	unsigned long execution_time = 0;

	if (enable_sys_trace == 1)
	{
		process_stats_array[currpid].was_active_during_trace = 1;	// Flag the current process as active
		process_stats_array[currpid].syscall_freq[SCOUNT_INDEX]++;		// Count the scount sys call occurrence
		start_time = ctr1000; 	// Get the start time for the current execution of the system call from the ctr1000 register
	}
	//-------------------------- SYSCALL TRACE part END---------------------------

extern	struct	sentry	semaph[];

	if (isbadsem(sem) || semaph[sem].sstate==SFREE) {
		//-------------------------- SYSCALL TRACE part START ---------------------------
		if (enable_sys_trace == 1)
		{
			end_time = ctr1000; 	// Get the end time for the current execution of the system call from the ctr1000 register
			execution_time = (end_time - start_time);
			process_stats_array[currpid].avg_execution_time[SCOUNT_INDEX] += execution_time;	// Accumulate the current execution time to the process_stats_array[currpid].avg_execution_time[SCOUNT_INDEX]
		}
		//-------------------------- SYSCALL TRACE part END ---------------------------
		return(SYSERR);
	}
	int result = semaph[sem].semcnt;

	//-------------------------- SYSCALL TRACE part START ---------------------------
	if (enable_sys_trace == 1)
	{
		end_time = ctr1000; 	// Get the end time for the current execution of the system call from the ctr1000 register
		execution_time = (end_time - start_time);
		process_stats_array[currpid].avg_execution_time[SCOUNT_INDEX] += execution_time;	// Accumulate the current execution time to the process_stats_array[currpid].avg_execution_time[SCOUNT_INDEX]
	}
	//-------------------------- SYSCALL TRACE part END ---------------------------

	return(result);
}
