/* xm.c = xmmap xmunmap */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <paging.h>


/*-------------------------------------------------------------------------
 * xm : extended memory
 * xmmap - map the virtual page to the backing store source with a 
 * permitted access range of npages (<= 256) for the calling process. Using bsm.c functions and data structures
 * 
 * Return OK if the call succeeded and SYSERR if it failed for any reason.
 * Map between npages number of pages starting from virtpage at the virtual memory of process currpid, and the 'source' backing-store 
 *-------------------------------------------------------------------------
 */

SYSCALL xmmap(int virtpage, bsd_t source, int npages)
{
    STATWORD ps;    // STATWORD is a typedef: typedef short STATWORD[1]. So ps is a an array name of size 1
    // ps is a 16 bit int, where different bits represent different interrupt flags
    
    // ** PAUSE INTERRUPTS because we are using shared data structure bsm_tab[]. Make the below region atomic ** 
    disable(ps);    // The current interrupt mask is taken from the CPUs Interrupt Mask Register (IMR). It is then stored in ps variable, bitwise. 
    // Once stored, the interrupts are disabled by setting the processor's interrupt flag to 0, using the 'cli' instruction which clears out the interrup-flag (IF) register to 0. This pauses all the interrupts. 
    // When restore(ps) is called, the stored state it retrieved from the ps , and the interrupts are again allowed
    

    // PARAMTER VALIDITY CHECK: virtpage
    if ( !(virtpage >= 4096) )
    {
        kprintf("xmmap error: Mapping invalid memory page: Not a virtual memory page");
        restore(ps);
        return SYSERR;
    }

     // PARAMTER VALIDITY CHECK: source
    if ( !(source >= 0 && source <8) )
    {
        kprintf("xmma error: Invalid backing store id");
        restore(ps);
        return SYSERR;
    }

    // PARAMTER VALIDITY CHECK: npages
    if (npages <= 0 || npages > 256)
    {
        kprintf("xmmap error: cannot map more than 256 pages into backing store. Bigger than backing store");
        restore(ps);
        return SYSERR;
    }

    // **bsm_tab[] and bsm_map() are declared in paging.h and defined in bsm.c**
    // *** Might have to remove this later on, as it allows mapping only once, even if memory is left over
    // bsm can be shared
    // if the virtual memory uses bsm then only it cannot be shared, otherwise it is okay --->>> so changing the checking condition.
    if (bsm_tab[source].bs_vheap == 1)
    {
        kprintf("The backing store id source is aleady mapped");
        restore(ps);
        return SYSERR;
    }

    // Now perform the actual mapping
    if (bsm_map(currpid, virtpage, source, npages) == SYSERR)
    {
        kprintf("xmmap error: failed to map backing store %d for process %d\n", source, currpid);
        restore(ps);
        return SYSERR;
    }
    bsm_tab[source].bs_status = BSM_MAPPED;

    // kprintf("xmmap: Mapped %d virtual pages starting from %d to backing store %d\n", 
    //     npages, virtpage, source);

    restore(ps);

    return OK;
}



/*-------------------------------------------------------------------------
 * xmunmap - free the xmmapping corresponding to virtpage for the calling 
 * process (currpid)
 * 
 * This call should not affect any other processes' xmmappings.
 * 
 * Return OK if the unmapping succeeded. Return SYSERR if the unmapping
 * failed or virtpage did not correspond to an existing xmmapping for
 * the calling process.
 *-------------------------------------------------------------------------
 */
SYSCALL xmunmap(int virtpage)
{
    STATWORD ps;
    disable(ps);
    
    // Paramter validity check
    if (virtpage < 4096)
    {
        kprintf("xmunmap-error: Invalid virtual page\n");
        restore(ps);
        return SYSERR;
    }

    // Run the bsm_unmap() function and catch error 
    if ( bsm_unmap(currpid, virtpage) == SYSERR )
    {
        kprintf("The virtual page number %d of process: %d is not available in any of the backing stores \n", virtpage, currpid);
        restore(ps);
        return SYSERR;
    }
    
    //kprintf("xmunmap: Unmapped virtual page %d of process: %d \n", virtpage, currpid);

    write_cr3(proctab[currpid].pdbr);
    
    restore(ps);
    return OK;
}

