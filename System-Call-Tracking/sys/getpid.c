/* getpid.c - getpid */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include "lab0.h"

/*------------------------------------------------------------------------
 * getpid  --  get the process id of currently executing process
 *------------------------------------------------------------------------
 */
SYSCALL getpid()
{
	//-------------------------- SYSCALL TRACE part START---------------------------
	unsigned long start_time = 0;
	unsigned long end_time = 0;
	unsigned long execution_time = 0;

	if (enable_sys_trace == 1)
	{
		process_stats_array[currpid].was_active_during_trace = 1;	// Flag the current process as active
		process_stats_array[currpid].syscall_freq[GETPID_INDEX]++;		// Count the getpid sys call occurrence
		start_time = ctr1000; 	// Get the start time for the current execution of the system call from the ctr1000 register
	}
	//-------------------------- SYSCALL TRACE part END---------------------------

	int result = currpid;

	//-------------------------- SYSCALL TRACE part START ---------------------------
	if (enable_sys_trace == 1)
	{
		end_time = ctr1000; 	// Get the end time for the current execution of the system call from the ctr1000 register
		execution_time = (end_time - start_time);
		process_stats_array[currpid].avg_execution_time[GETPID_INDEX] += execution_time;	// Accumulate the current execution time to the process_stats_array[currpid].avg_execution_time[GETPID_INDEX]
	}
	//-------------------------- SYSCALL TRACE part END ---------------------------

	return(result);
}
