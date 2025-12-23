#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <q.h>
#include <math.h>
#include "sched.h"


/*-----------------------------------------------------------------------
 *  Runs a scheduling algorithm based on exponential distribution algorithm 
 *  Gets called in resched.c based on scheduling class set currently
 * 
 *	
 *
 *------------------------------------------------------------------------
 */


int exp_sched()
{
    register struct	pentry	*optr;	/* pointer to old process entry */
	register struct	pentry	*nptr;	/* pointer to new process entry */

    optr = &proctab[currpid];   // Get the pointer to the current process

    double rand = expdev(0.1);  // Generate a random number based on exponential distribution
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

        return OK;      // Dont execute further code. No scheduling to be done, because ready-que is empty
    }

    // Corner Case Check
    // If rand is higher than or equal to the maximum priority.
    if ( rand >= q[q[rdytail].qprev].qkey )
    {
        //Corner case: If currenty running process is higher priority than the highest in the ready queue, 
        //just continue running, even if it is between rand and highest priority or if it is higher than rand  *** <<CHECK>> ***
        if ( (optr->pprio > q[q[rdytail].qprev].qkey) )
        {
            return OK;
        }
        chosen_pid =  q[rdytail].qprev;
    }
    
    // Corner Case Check
    // If rand is lower than or equal to the lowest priority.
    else if ( rand < q[q[rdyhead].qnext].qkey )
    {
        // CORNER CASE: If currently running process has a priority between rand and the lowest priority process in the ready queue, 
        // just continue running current process because only that satisifies the condition
        if ( (optr->pprio < q[q[rdyhead].qnext].qkey ) && (optr->pprio >= rand) )
        {
            return OK;
        }
        chosen_pid =  q[rdyhead].qnext;
    }

    else
    {    
        // Iterate back from the tail of the ready queue to find the process with the lowest priority higher than the rand
        int prev = rdytail; // Highest priority element in the que 
        
        while (q[prev].qkey > rand)
            prev = q[prev].qprev;

        // now prev is the index of one node previous to the node that we want to choose. Make chosen_ind to be the index of the node what we actually choose
        int chosen_ind = q[prev].qnext;        

        // If there are several processes with the same priority as q[chosen_ind], iterate to the right most process with that same priority
        // FAIRNESS: This is to enable fair rotation among processes with the same priority. 
        // The insert() function iterates from left to right (tail to head) and inserts at the left most possible position.
        // So, by iterating to the right most position, we enable automatic rotation every time the resched() function is called 
        while ( q[chosen_ind].qkey == q[q[chosen_ind].qnext].qkey )
            chosen_ind = q[chosen_ind].qnext;

        // The pid of the process that is chosen based on the exponential scheduling algorithm
        chosen_pid = chosen_ind;   
    }
    
    // Validate chosen_pid
    if (chosen_pid == -1 || chosen_pid >= NPROC || chosen_pid < 0)
    {
        kprintf("Invalid chosen_pid: %d\n", chosen_pid);
        return OK;
    }

    // CORNER CASE: Check if the current process is a better candidate than the one taken from ready queue (Closer to rand value). If so just continue running.
    // Check if current process is in between rand and chosen_pid process
    if ( (optr->pprio >= rand) && (optr->pprio < q[chosen_pid].qkey) )
    {
        return(OK);     // The currently running process is a better candidate, dont do anything
    }


    // Pause the currently running process and put it back in ready queue 
    // ******* CAUTION: Make sure you dont put NULL process into the ready queue *******
    if ( optr->pstate == PRCURR && currpid != NULLPROC )
	{
		optr->pstate = PRREADY;
		insert(currpid,rdyhead,optr->pprio);	// Put the current process in the ready queue
	}

    // Remove the process chosen_pid from the readyqueue, and mark chosen_pid as Currently-Running
	dequeue(chosen_pid);   // From queue.c , removes node from the ready-queue
    nptr = &proctab[chosen_pid];   // pentry pointer to the chosen_pid in the proctab[]
	nptr->pstate = PRCURR;		/* mark chosen_pid as currently running */
	currpid = chosen_pid;		/* update current process ID */


    // Context Switch to the new process
    ctxsw((int)&optr->pesp, (int)optr->pirmask, (int)&nptr->pesp, (int)nptr->pirmask);

    return(OK);
}