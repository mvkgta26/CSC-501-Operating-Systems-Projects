#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <stdio.h>
#include "lab0.h"


// Create a global array of process_stats structs. The struct in index 'i' pertains to the process-id 'i'.
struct process_stats process_stats_array[NPROC];
int enable_sys_trace = 0;   // A global flag to enable system-call trace among all system calls

// An array of string literals with system call names for printing purpose
const char* syscall_name_arr[] = {
    "sys_freemem", "sys_chprio", "sys_getpid", "sys_getprio", "sys_gettime",
    "sys_kill", "sys_receive", "sys_recvclr", "sys_recvtim", "sys_resume",
    "sys_scount", "sys_sdelete", "sys_send", "sys_setdev", "sys_setnok",
    "sys_screate", "sys_signal", "sys_signaln", "sys_sleep", "sys_sleep10",
    "sys_sleep100", "sys_sleep1000", "sys_sreset", "sys_stacktrace", 
    "sys_suspend", "sys_unsleep", "sys_wait"
};


// Print statistics for the system-calls that were called for the processes that ran
void printsyscallsummary()
{
    // Check which processes were active during trace run and print their output
    for (int i=0; i < NPROC; i++)
    {
        // Check if process with process-id 'i' was active
        if ( process_stats_array[i].was_active_during_trace == 1 )
        {
            kprintf ("Process [pid:%d]\n", i);

            // Check which system calls were executed by the process. Print only their output
            for (int j=0; j<NUM_SYSCALLS; j++)
            {
                if (process_stats_array[i].syscall_freq[j] > 0)
                {
                    kprintf("    Syscall: %s, count: %d, average execution time: %lu (ms)\n", syscall_name_arr[j], process_stats_array[i].syscall_freq[j], process_stats_array[i].avg_execution_time[j]);
                }
            }
        }
    }
}


int syscallsummary_start()
{
    // Enable tracing
    enable_sys_trace = 1;
    
    // --- Intialize the process_stats_array with 0 values -----
    // Iterate each process_stats struct in the process_stats_array
    for (int i=0; i < NPROC; i++)
    {
        process_stats_array[i].was_active_during_trace = 0;

        // Iterate all the system calls for each process's process_stats struct
        for (int j=0; j<NUM_SYSCALLS; j++)
        {
            process_stats_array[i].syscall_freq[j] = 0;
            process_stats_array[i].avg_execution_time[j] = 0;
        }
    }
   
    return 1;
}

int syscallsummary_stop()
{
    // Disable tracing
    enable_sys_trace = 0;
    
    // Calculate averages for all active processes
    for (int i=0; i < NPROC; i++)
    {

        // Check if process with process-id 'i' was active
        if ( process_stats_array[i].was_active_during_trace == 1 )
        {
            // Check which system calls were executed by the process and calculate averages across all the processes
            for (int j=0; j<NUM_SYSCALLS; j++)
            {
                if (process_stats_array[i].syscall_freq[j] > 0)
                {
                    process_stats_array[i].avg_execution_time[j] = process_stats_array[i].avg_execution_time[j] / process_stats_array[i].syscall_freq[j];
                }
            }
        }
    } 
    return 1;
}