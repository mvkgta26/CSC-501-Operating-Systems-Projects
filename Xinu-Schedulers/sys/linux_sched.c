#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <q.h>
#include <math.h>
#include "sched.h"

//Global variables
int epoch_num = 0;


// Iterate through all the existing processes in the system and intialize the pquantum and pgoodness values
void start_epoch()
{
    epoch_num++;
 
    // Iterate the process-table and set the initial goodness and quantum values to all the exisiting processes
    for (int i=1; i<NPROC; i++)
    {
        struct pentry* curr_pentry = &proctab[i];
        
        // Check if process with pid actually exists, if so initialize pquantum and pgooodness values
        if ( curr_pentry->pstate != PRFREE ) //&& curr_pentry->pstate != PRSUSP )
        {
            // Initialize pquantum for the epoch: Takes care of both cases , even if carried over pquantum == 0, because the floor term just goes to 0. Otherwise pquantum gets assigned the new adjusted priority.
            curr_pentry->pquantum = curr_pentry->pprio + curr_pentry->pquant_remaining/2;   // floor by default in integer division
            curr_pentry->pquant_remaining = curr_pentry->pquantum;
        }
    }
}

// Go through the process table and find the process with max goodness value. Returns max_goodness_pid
int update_and_find_max_goodness_proc()
{
    // Iterate all the non-free processes and set their pgoodness values
    for (int i=1; i<NPROC; i++)
    {
        struct pentry* curr_pentry = &proctab[i];

        // Set pgoodness value of all the available processes
        if ( curr_pentry->pstate != PRFREE && i != NULLPROC )
        {
            // If the process is done running for the current epoch, reset the pgoodness value
            if (curr_pentry->pquant_remaining == 0)
            {
                curr_pentry->pgoodness = 0;
            }

            // If it is not done running, recalculate the pgoodness value
            else
            {
                curr_pentry->pgoodness = curr_pentry->pprio + curr_pentry->pquant_remaining;
            }
        }
    }

    // Iterate through all the ready or current processes and get the max_goodness_pid. If there are no current or ready process with non-zero pgoodness, return -1
    // *** Imp Corner Case:
    // max_goodness set to 0 to prevent process with goodness 0 from executing. Inside an epoch, there can be newly resumed ready process waiting with goodness 0, but you shuld run them only in the next epoch
    int max_goodness = 0;   
    int max_goodness_pid = -1;
    for (int i=1; i<NPROC; i++)
    {

        struct pentry* curr_pentry = &proctab[i];

        if ( ( (curr_pentry->pstate == PRREADY) || ((curr_pentry->pstate == PRCURR)) ) && curr_pentry->pgoodness != 0 )
        {
            if ( curr_pentry->pgoodness > max_goodness )            // Handle process with same pgoodness values??
            {
                max_goodness = curr_pentry->pgoodness;
                max_goodness_pid = i;
            }
        }
    }

    return max_goodness_pid;
}


// This gets called whenever there is a scheduling decision is to be made, when reched() is called
int core_linux_scheduler()
{

    register struct	pentry	*optr;	/* pointer to old process entry */
	register struct	pentry	*nptr;	/* pointer to new process entry */
    optr = &proctab[currpid];   // Get the pointer to the current process

    int chosen_pid = -1;
    
    // CORNER CASE : TRAP :  If the ready queue is empty.
    if ( q[rdyhead].qnext == rdytail )
    {  
        // No other process is currently running, invoke the NULL process. 
        if ((optr->pstate != PRCURR))
        {
            nptr = &proctab[NULLPROC]; // Get the pentry of the NULL process
            currpid = NULLPROC;  // Update current process ID
            
            // Context Switch to the NULL process. No need to set pstate to PRCURR for NULLPROC because it is special
            ctxsw((int)&optr->pesp, (int)optr->pirmask, (int)&nptr->pesp, (int)nptr->pirmask);
        }
    }


    // Store the pquant_remaining for currently running process that completed or is interrupted. Make sure it is not the first main process
    if (optr->pstate==PRCURR && optr->pprio != 0 && ((epoch_num != 0) ) )
    {
        optr->pquant_remaining = preempt>0 ? preempt : 0;   // Update the pquant_remaining of old process
    }
    

    chosen_pid = update_and_find_max_goodness_proc();   // Get the pid of the process with the maximum goodness only among all the ready processes

    // If no current or ready process, start a new epoch
    if ( chosen_pid == -1 && currpid != NULLPROC )
    {
        start_epoch();
        chosen_pid = update_and_find_max_goodness_proc();
    }
    
    // Validate chosen_pid
    if (chosen_pid == -1 || chosen_pid >= NPROC || chosen_pid < 0)
    {
        return SYSERR;
    }

    // Corner-Case: Main process comes in without preempt value set
    int visited = 0;
    if ( epoch_num == 1 && visited == 0 )
    {
       visited = 1; 
        #ifdef	RTCLOCK
            preempt = optr->pquant_remaining;		/* reset preemption counter	*/ // Round robin time sliced scheduling  // The preempt variable is used in clkint.S and ssclock.c. It autodecrements and triggers a resched() call when it is done
        #endif
    }


    // // If no process change, stop execution here.
    if (chosen_pid == currpid)
    {
        return OK;
    }


    // ***** Switch process and make ready queue changes **********
    // If there is a process currently running, move it back to READY state.
    if ( optr->pstate == PRCURR && currpid != NULLPROC )
	{
		optr->pstate = PRREADY;
		insert(currpid,rdyhead,optr->pprio);	// Put the current process in the ready queue
	}

    // Remove the chosen_pid process from the readyqueue, and mark chosen_pid as Currently-Running
	dequeue(chosen_pid);   // From queue.c , removes node from the ready-queue
    nptr = &proctab[chosen_pid];   // pentry pointer to the chosen_pid in the proctab[]
	nptr->pstate = PRCURR;		/* mark chosen_pid as currently running */
    currpid = chosen_pid;

    // Set preempt for the new process that is about to switch
    #ifdef	RTCLOCK
        preempt = nptr->pquant_remaining;		/* reset preemption counter	*/ // Round robin time sliced scheduling  // The preempt variable is used in clkint.S and ssclock.c. It autodecrements and triggers a resched() call when it is done
    #endif

    // ********** Process Context Switch ************

    // Context Switch to the new process
    ctxsw((int)&optr->pesp, (int)optr->pirmask, (int)&nptr->pesp, (int)nptr->pirmask);

    return OK;
}



