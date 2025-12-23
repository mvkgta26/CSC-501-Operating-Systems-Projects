/* create.c - create, newpid */
    
#include <conf.h>
#include <i386.h>
#include <kernel.h>
#include <proc.h>
#include <sem.h>
#include <mem.h>
#include <io.h>
#include <stdio.h>

LOCAL int newpid();	// Declare here because function is used first and defined later

/*------------------------------------------------------------------------
 *  create  -  create a process to start running a procedure
 *------------------------------------------------------------------------
 */

// int* procaddr: Function pointer to the entry function of the process that is to execute. It is the address to the code of the entry function of the process in the main memory that will be executed.
// int ssize: Size of the process stack. In this OS, the process stack is fixed with a maximum size.
// int nargs: Number of arguments passed to the entry point function of the process
// args: The first entry in the arguemnts array[]. The function takes the address of the args, and iterates using that to get all the other nargs arguments
SYSCALL create(procaddr,ssize,priority,name,nargs,args)
	int	*procaddr;		/* procedure address		*/
	int	ssize;			/* stack size in words		*/
	int	priority;		/* process priority > 0		*/
	char	*name;			/* name (for debugging)		*/
	int	nargs;			/* number of args that follow	*/
	long	args;			/* arguments (treated like an	*/
					/* array in the code)		*/
{
	unsigned long	savsp, *pushsp;
	STATWORD 	ps;    
	int		pid;		/* stores new process id	*/
	struct	pentry	*pptr;		/* pointer to proc. table entry */
	int		i;
	unsigned long	*a;		/* points to list of args	*/
	unsigned long	*saddr;		/* stack address		*/
	int		INITRET();

	// ps is like a snapshot of all the CPU's interrupt related settings (Interrupt state: What interrupts are allowed and what kinds are masked).
	// disable(ps): Saves current interrupt state, and disables all interrupts
	disable(ps);

	// Minimum stack size check
	if (ssize < MINSTK)
		ssize = MINSTK;

	ssize = (int) roundew(ssize);	// round up the size
	
	// getstk() : From getstk.c, which is a kernel function
	// It allocates a stack memory of size: ssize and returns the address
	// If there is an error while allocating the stack, or while getting a new allocating a new pid, or priority is wrong,
	// restore the interrupt state and return an error
	if (((saddr = (unsigned long *)getstk(ssize)) == (unsigned long *)SYSERR ) ||
	    (pid=newpid()) == SYSERR || 
		priority < 1 ) 
	{
		restore(ps);
		return(SYSERR);
	}

	numproc++;
	pptr = &proctab[pid];

	pptr->fildes[0] = 0;	/* stdin set to console */
	pptr->fildes[1] = 0;	/* stdout set to console */
	pptr->fildes[2] = 0;	/* stderr set to console */

	// Streams other than stdin, stdout and stderr
	for (i=3; i < _NFILE; i++)	/* others set to unused */
		pptr->fildes[i] = FDFREE;

	// Mark the new process entry (pptr) in the proctab[] as suspended
	// Give it the name from the input name[]
	pptr->pstate = PRSUSP;	// Macro for process suspended state : Process is created but not running. It has to be resumed to start running.
	for (i=0 ; i<PNMLEN && (int)(pptr->pname[i]=name[i])!=0 ; i++);

	// Set the process table entry parameters
	pptr->pprio = priority;
	pptr->pbase = (long) saddr;
	pptr->pstklen = ssize;
	pptr->psem = 0;
	pptr->phasmsg = FALSE;
	pptr->plimit = pptr->pbase - ssize + sizeof (long);	
	pptr->pirmask[0] = 0;
	pptr->pnxtkin = BADPID;
	pptr->pdevs[0] = pptr->pdevs[1] = pptr->ppagedev = BADDEV;
	
	/* INITIALIZE LINUX SCHEDULER PARAMETERS */
	pptr->pquantum = 0;
	pptr->pgoodness = 0;
	pptr->pquant_remaining = 0;
	


	/* Bottom of stack (Upward growing stack??) */
	*saddr = MAGIC;	// Special random number at the bottom of the proecss stack, used in preventing stack overflow mechanism
	savsp = (unsigned long)saddr;	// Saved stack pointer to where the magic number is stored, bottom boundary

	/*  set pargs of pptr entry in proctab */
	pptr->pargs = nargs;	// Store the number of arguments in the process
	
	
// ------------------ Create an initial dummy context in the process stack frame top ------------
// --- The process starts with initial context of arguments, function return address, function code address and dummy register values------
	
	// -- Push function arguments into the process stack frame --
	a = (unsigned long *)(&args) + (nargs-1); /* Sets a to point to the last argument in the argument list. last argument	*/
	
	for ( ; nargs > 0 ; nargs--)	/* machine dependent; copy args	*/
		*--saddr = *a--;	/* pushes function arguments onto the created process' stack	*/
	*--saddr = (long)INITRET;	/* Into the process stack, pushes return address of the cleanup-function: the address where the process will return to when it finishes executing	*/

	// Set pptr entry's paddr field to the address where the function code is located. (It is not in this stack, but somewhere else) 
	// Also store the function code address in the stack location
	*--saddr = pptr->paddr = (long)procaddr; /* */
	*--saddr = savsp;		/*  Place the address of the bottom final-line in stack with the magic number into the current location in stack for context. MAGIC number entry fake frame ptr for procaddr	*/
	savsp = (unsigned long) saddr;	// Now savsp will hold the top of the stack so far. This will be where we put the %ebp register value later on

/* this must match what ctxsw expects: flags, regs, old SP */
/* emulate 386 "pushal" instruction */
	// Uses as storage for register value onto stack
	*--saddr = 0;	// Decrement the saddr pointer and then write into the new saddr location
	*--saddr = 0;	/* %eax */	// initialize all registers to 0
	*--saddr = 0;	/* %ecx */
	*--saddr = 0;	/* %edx */
	*--saddr = 0;	/* %ebx */
	*--saddr = 0;	/* %esp; fill in below */
	pushsp = saddr;		// The current saddr location at the stack will hold the pushsp of the process-entry
	*--saddr = savsp;	/* %ebp */
	*--saddr = 0;		/* %esi */
	*--saddr = 0;		/* %edi */


	// Write the latest saddr location into the stack at the location for pushsp 
	// Also write pushesp value into the pesp entry of the pptr
	*pushsp = pptr->pesp = (unsigned long)saddr;	


	// Restore the interrupt state
	restore(ps);
	return(pid);
}

/*------------------------------------------------------------------------
 * newpid  --  obtain a new (free) process id
 *------------------------------------------------------------------------
 */


// Function to find a empty entry in the proctab[]
// Iterate NPROC pids in the process table proctab[]. 
// Once you find a free proctab[i] entry, then assign 'i' as the new pid.
LOCAL int newpid()
{
	int	pid;			/* process id to return		*/
	int	i;

	for (i=0 ; i<NPROC ; i++) {	/* check all NPROC slots	*/
		if ( (pid=nextproc--) <= 0)
			nextproc = NPROC-1;
		if (proctab[pid].pstate == PRFREE)
			return(pid);
	}
	return(SYSERR);
}
