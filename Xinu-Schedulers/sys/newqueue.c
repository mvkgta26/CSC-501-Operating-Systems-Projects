/* newqueue.c  -  newqueue */

#include <conf.h>
#include <kernel.h>
#include <q.h>

/*------------------------------------------------------------------------
 * newqueue  --  initialize a new list in the q structure
 *------------------------------------------------------------------------
 */

 // Create a new empty ready queue, implemented as a doubly linked list. Called 'q', declared in q.h
int newqueue()
{

	// qent is the struct for each node of the linked-list. qent: qkey, qnext, qprev
	// q is an array of qent struct node. 
	// The index in the q[] array will represent the process pid
	// The proper initialization of this ready queue happens in initialize.c. See line 135 and 180. nextqueue starts with value of NPROC

	struct	qent	*hptr;
	struct	qent	*tptr;
	int	hindex, tindex;


	// If number of processes NPROC = 30, the indices 0-29 are for actual processes. Each index is one pid.
	// The index 30 is for head and index 31 is for tail. The head and tail are not for actual processes, but for "bookends" of the queue
	hptr = &q[ hindex=nextqueue++ ]; /* assign and rememeber queue	*/
	tptr = &q[ tindex=nextqueue++ ]; /* index values for head&tail	*/
	hptr->qnext = tindex;
	hptr->qprev = EMPTY;
	hptr->qkey  = MININT;	// Assign MININT as the value for the head node. From kernel.h, same as INT_MIN. TO ENSURE HEAD IS ALWAYS LOWEST PRIORITY.
	tptr->qnext = EMPTY;	
	tptr->qprev = hindex;
	tptr->qkey  = MAXINT;	// Assign MAXINT as the value for the tail node. From kernel.h, same as INT_MAX. TO ENSURE TAIL IS ALWAYS HIGHEST PRIORITY
	return(hindex);
}
