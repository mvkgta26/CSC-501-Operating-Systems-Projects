#ifndef _LAB0_H
#define _LAB0_H

#include <proc.h>  // For NPROC, currpid, proctab

#define NUM_SYSCALLS 27

// Macros for index for each system-call
#define FREEMEM_INDEX 0
#define CHPRIO_INDEX 1
#define GETPID_INDEX 2
#define GETPRIO_INDEX 3
#define GETTIME_INDEX 4
#define KILL_INDEX 5
#define RECEIVE_INDEX 6
#define RECVCLR_INDEX 7
#define RECVTIM_INDEX 8
#define RESUME_INDEX 9
#define SCOUNT_INDEX 10
#define SDELETE_INDEX 11
#define SEND_INDEX 12
#define SETDEV_INDEX 13
#define SETNOK_INDEX 14
#define SCREATE_INDEX 15
#define SIGNAL_INDEX 16
#define SIGNALN_INDEX 17
#define SLEEP_INDEX 18
#define SLEEP10_INDEX 19
#define SLEEP100_INDEX 20
#define SLEEP1000_INDEX 21
#define SRESET_INDEX 22
#define STACKTRACE_INDEX 23
#define SUSPEND_INDEX 24
#define UNSLEEP_INDEX 25
#define WAIT_INDEX 26


//----- Task-1 ------
long int zfunction(long int param);
//-------------------

//----- Task-3 ------
void printprocstks(int priority);
void printsyscallsummary();
int syscallsummary_start();
int syscallsummary_stop();

// The struct to hold details related to all the system calls for a specific process
struct process_stats 
{
    int pid;
    int was_active_during_trace;     // To track if the process ran during the trace period
    int syscall_freq[NUM_SYSCALLS];     //syscall_freq[SYSCALL_INDEX] is the number of system calls of the system call SYSCALL_INDEX, made by the process pid
    unsigned long avg_execution_time[NUM_SYSCALLS];   //avg_execution_time[SYSCALL_INDEX] is the average execution time taken by the system call SYSCALL_INDEX, made by the process pid 
};

extern struct process_stats process_stats_array[NPROC];    // Declare an array of NPROC process_stat structs
extern int enable_sys_trace;    // Enable system call trace flag
extern unsigned long ctr1000;   // Declare ctr1000 from clkinit.c
//--------------------

#endif
