/* vfreemem.c - vfreemem */

#include <conf.h>
#include <kernel.h>
#include <mem.h>
#include <proc.h>
#include <paging.h>

extern struct pentry proctab[];

/*------------------------------------------------------------------------
 * vfreemem - free a virtual memory block, returning it to vmemlist
 *------------------------------------------------------------------------
 */
SYSCALL vfreemem(struct mblock *block, unsigned size)
{
    STATWORD ps;    
    struct mblock *p, *q;
    unsigned top;
    unsigned long vstart, vend;
    struct pentry *pptr = &proctab[currpid];

    // Get virtual heap range for current process
    vstart = pptr->vhpno * NBPG;
    vend   = (pptr->vhpno + pptr->vhpnpages) * NBPG;

    if (size == 0 || (unsigned)block < vstart || (unsigned)block >= vend)
    {
        kprintf("\n vfreemem error: block requested is out of range (0x%08x not in [0x%08x, 0x%08x))",
                (unsigned)block, (unsigned)vstart, (unsigned)vend);
        return SYSERR;
    }

    size = (unsigned)roundmb(size);
    disable(ps);

    for (p = pptr->vmemlist->mnext, q = pptr->vmemlist;
         p != (struct mblock *)NULL && p < block;
         q = p, p = p->mnext)
        ;

    if (((top = q->mlen + (unsigned)q) > (unsigned)block && q != pptr->vmemlist) ||
        (p != NULL && (size + (unsigned)block) > (unsigned)p))
    {
        restore(ps);
        return SYSERR;
    }

    if (q != pptr->vmemlist && top == (unsigned)block)
        q->mlen += size;
    else
    {
        block->mlen = size;
        block->mnext = p;
        q->mnext = block;
        q = block;
    }

    if ((unsigned)(q->mlen + (unsigned)q) == (unsigned)p)
    {
        q->mlen += p->mlen;
        q->mnext = p->mnext;
    }

    restore(ps);
    return OK;
}
