/* vcreate.c - vcreate */

#include <conf.h>
#include <i386.h>
#include <kernel.h>
#include <proc.h>
#include <sem.h>
#include <mem.h>
#include <io.h>
#include <paging.h>

LOCAL newpid();

/*------------------------------------------------------------------------
 * vcreate - create a process with its own private virtual heap
 *------------------------------------------------------------------------
 */
SYSCALL vcreate(int *procaddr, int ssize, int hsize, int priority,
                char *name, int nargs, long args)
{
    STATWORD ps;
    disable(ps);

    int pid;
    int bs_id;
    struct mblock *heap_head;

    /* ---------------- Sanity Checks ---------------- */
    if (hsize <= 0 || hsize > (8 * 256)) {
        restore(ps);
        return SYSERR;
    }

    /* Step 1: Create the process normally using create() */
    pid = create(procaddr, ssize, priority, name, nargs, args);
    if (pid == SYSERR) {
        restore(ps);
        return SYSERR;
    }

    /* Step 2: Allocate a free backing store for private heap */
    if (get_bsm(&bs_id) == SYSERR) {
        restore(ps);
        return SYSERR;
    }

    /* Step 3: Map the backing store to the process’s virtual heap */
    /* Virtual heap always starts at page 4096 (0x40000000) */
    if (bsm_map(pid, 4096, bs_id, hsize) == SYSERR) {
        restore(ps);
        return SYSERR;
    }

    /* Step 4: Mark the backing store as private */
    bsm_tab[bs_id].bs_vheap = 1;        // mark as private heap
    bsm_tab[bs_id].bs_pid[pid] = 1;     // associate this PID
    bsm_tab[bs_id].bs_vpno[pid] = 4096; // starting virtual page
    bsm_tab[bs_id].bs_npages = hsize;
    bsm_tab[bs_id].bs_total_process_in = 1;

    /* Step 5: Initialize the backing store’s memory region */
    heap_head = (struct mblock *)(BACKING_STORE_BASE + bs_id * BACKING_STORE_UNIT_SIZE);
    heap_head->mlen  = hsize * NBPG;  // total bytes in heap
    heap_head->mnext = NULL;          // no next block yet

    /* Step 6: Update process table entries */
    proctab[pid].store = bs_id;
    proctab[pid].vhpno = 4096;
    proctab[pid].vhpnpages = hsize;

    /* Step 7: Initialize the process’s virtual memory free list */
    proctab[pid].vmemlist = getmem(sizeof(struct mblock));
    if (proctab[pid].vmemlist == (struct mblock *)SYSERR) {
        restore(ps);
        return SYSERR;
    }

    proctab[pid].vmemlist->mnext = (struct mblock *)(4096 * NBPG); // start of heap
    proctab[pid].vmemlist->mlen  = hsize * NBPG;                   // heap size in bytes

    restore(ps);
    return pid;
}

/*------------------------------------------------------------------------
 * newpid  --  obtain a new (free) process id
 *------------------------------------------------------------------------
 */
LOCAL newpid()
{
    int pid;
    int i;

    for (i = 0; i < NPROC; i++) { /* check all NPROC slots */
        if ((pid = nextproc--) <= 0)
            nextproc = NPROC - 1;
        if (proctab[pid].pstate == PRFREE)
            return pid;
    }
    return SYSERR;
}
