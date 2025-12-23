/* gettime.c - gettime */

#include <conf.h>
#include <kernel.h>
#include <date.h>
#include "lab0.h"

extern int getutim(unsigned long *);

/*------------------------------------------------------------------------
 *  gettime  -  get local time in seconds past Jan 1, 1970
 *------------------------------------------------------------------------
 */
SYSCALL	gettime(long *timvar)
{
	//-------------------------- SYSCALL TRACE part START---------------------------
	unsigned long start_time = 0;
	unsigned long end_time = 0;
	unsigned long execution_time = 0;

	if (enable_sys_trace == 1)
	{
		process_stats_array[currpid].was_active_during_trace = 1;	// Flag the current process as active
		process_stats_array[currpid].syscall_freq[GETTIME_INDEX]++;		// Count the gettime sys call occurrence
		start_time = ctr1000; 	// Get the start time for the current execution of the system call from the ctr1000 register
	}
	//-------------------------- SYSCALL TRACE part END---------------------------

    /* long	now; */

	/* FIXME -- no getutim */

	//-------------------------- SYSCALL TRACE part START ---------------------------
	if (enable_sys_trace == 1)
	{
		end_time = ctr1000; 	// Get the end time for the current execution of the system call from the ctr1000 register
		execution_time = (end_time - start_time);
		process_stats_array[currpid].avg_execution_time[GETTIME_INDEX] += execution_time;	// Accumulate the current execution time to the process_stats_array[currpid].avg_execution_time[GETTIME_INDEX]
	}
	//-------------------------- SYSCALL TRACE part END ---------------------------

    return OK;
}
