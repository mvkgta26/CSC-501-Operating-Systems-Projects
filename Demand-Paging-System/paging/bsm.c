/* bsm.c - manage the backing store mapping*/

#include <conf.h>
#include <kernel.h>
#include <paging.h>
#include <proc.h>


/*
    bsm_tab[] declared in paging.h
    bsm_tab[] defined in initialize.h
    It is a an array of 8 elements, each element is a bsm_map_t struct
    Each row is a struct bsm_map_t. The struct is defined in paging.h
*/

/*-------------------------------------------------------------------------
 * init_bsm - initialize bsm_tab
 *-------------------------------------------------------------------------
 */
SYSCALL init_bsm()
{
    STATWORD ps; 
	disable(ps);
    // Initialize the bsm_tab[] with dummy values
    for (int i = 0; i < 8; i++) {
        bsm_tab[i].bs_status = BSM_UNMAPPED;
        for(int j=0; j < NPROC; j++){		
			bsm_tab[i].bs_pid[j] = 0;
        	bsm_tab[i].bs_vpno[j] = -1;
		}
        bsm_tab[i].bs_npages = -1;
        bsm_tab[i].bs_sem = 0;
        bsm_tab[i].bs_vheap = BSM_SHARED;
        bsm_tab[i].bs_total_process_in = 0;

    }
    restore(ps);
	return OK;	 
}

/*-------------------------------------------------------------------------
 * get_bsm - get a free entry from bsm_tab
 * Find the first backing store that is unmapped/available. Set the value of *avail as this backing-store id
 * out variables: avail
 *
 * If a backing store is available, the call returns OK and sets avail to the index of the free backing store.
 * 
 * If no backing stores are available, return SYSERR. You may set avail
 * to any value or not set it at all, since callers should always check
 * the return code prior to making use of out variables.
 *-------------------------------------------------------------------------
 */
SYSCALL get_bsm(int* avail)
{
    STATWORD ps; 
	disable(ps);

    for (int i=0; i<8; i++)
    {
        if (bsm_tab[i].bs_status == BSM_UNMAPPED)
        {
            bsm_tab[i].bs_status = BSM_MAPPED;
            *avail = i;
            return OK;
        }
    }
    // kprintf("get_bsm() error: No backing store available");
    return SYSERR;  /* No backing store available */
}


/*-------------------------------------------------------------------------
 * free_bsm - free backing store i in the bsm_tab
 *
 * Returns OK if the backing store was successfully freed or if the backing
 * store was already free.
 * 
 * Returns SYSERR if the backing store could not be successfully freed.
 *-------------------------------------------------------------------------
 */
SYSCALL free_bsm(int i)
{
    STATWORD ps;
    disable(ps);

    if( i < 0 || i >= 8 ){
        restore(ps);
		return SYSERR;
    }

    
    bsm_tab[i].bs_status = BSM_UNMAPPED;
	if(bsm_tab[i].bs_vheap == BSM_PRIV){	
		bsm_tab[i].bs_vheap = BSM_SHARED;
    }
	restore(ps);
	return OK;

}

/*-------------------------------------------------------------------------
 * bsm_lookup - find the backing store and page corresponding to the given
 * pid and vaddr.
 * 
 * out variables: store, pageth
 * 
 * If there is a corresponding backing store and the vaddr is valid,
 * return OK, set store to the backing store index, and pageth to the 
 * relative page number within the backing store.
 * 
 * If no mapping exists or the vaddr is invalid, return SYSERR. You
 * may set store and pageth to any value or not set them at all, since 
 * callers should always check the return code prior to making use of 
 * out variables.
 *-------------------------------------------------------------------------
 */
SYSCALL bsm_lookup(int pid, unsigned long vaddr, int *store, int *pageth)
{
    STATWORD ps;
    disable(ps);

    /* sanity check */
    // if (isbadpid(pid)) {
    //     restore(ps);
    //     return SYSERR;	        
    // }

    // kprintf("bsm_lookup dbg: NPROC=%d pid=%d vaddr=0x%08lx vpno=%d\n",
    //     NPROC, pid, vaddr, vaddr/NBPG);

    /* ---------------- Sanity Checks ---------------- */
    if (pid < 0 || pid >= NPROC) {                /* Invalid process ID */
        restore(ps);
        return SYSERR;
    }

    if ((unsigned long)vaddr < (4096UL * (unsigned long)NBPG)) {  
        /* Virtual address outside user space (approx check) */
        restore(ps);
        return SYSERR;
    }

    unsigned int vpno = (unsigned int)(vaddr / NBPG);   /* virtual page number */

    for (int i = 0; i < 8; i++) {
        if (bsm_tab[i].bs_status == BSM_MAPPED && bsm_tab[i].bs_pid[pid] == 1) {

            int base = bsm_tab[i].bs_vpno[pid];
            int npages = bsm_tab[i].bs_npages;

            /* Debug: show comparison for this candidate store */
            // kprintf("bsm_lookup dbg: pid=%d store=%d vpno=%d base=%d npages=%d ge=%d lt=%d\n",
            //         pid, i, vpno, base, npages,
            //         (vpno >= base), (vpno < base + npages));

            if (vpno >= base && vpno < base + npages) {
                *store = i;
                *pageth = vpno - base;
                restore(ps);
                return OK;
            }
        }
    }

    kprintf("bsm_lookup: no mapping for pid=%d vaddr=0x%08lx vpno=%d\n", pid, vaddr, vpno);
    // for (int i = 0; i < 8; i++) {
    //     kprintf("  store %d: status=%d pidflag=%d base=%d npages=%d vheap=%d total=%d\n",
    //             i,
    //             bsm_tab[i].bs_status,
    //             bsm_tab[i].bs_pid[pid],
    //             bsm_tab[i].bs_vpno[pid],
    //             bsm_tab[i].bs_npages,
    //             bsm_tab[i].bs_vheap,
    //             bsm_tab[i].bs_total_process_in);
    // }
    restore(ps);
    return SYSERR;
}

/*-------------------------------------------------------------------------
 
 * For backing store map data structure bsm_tab[]
 * bsm_map - add a mapping into bsm_tab for the given pid starting at the
 * vpno.    Mapping between npages number of pages starting from vpno at the virtual memory of pid, and backing store-id as source
 *-------------------------------------------------------------------------
 */
SYSCALL bsm_map(int pid, int vpno, int source, int npages)
{

    STATWORD ps;
	disable(ps);

    if (source < 0 || source >= 8){
        restore(ps);
        return SYSERR;
    }
        

    /* Private (vcreate) check: prevent other processes from using a private heap */
    if (bsm_tab[source].bs_vheap == BSM_PRIV && bsm_tab[source].bs_pid[pid] == 0) {
        /* Already marked private by another process */
        kprintf("bsm_map: pid %d denied access to private store %d\n", pid, source);
        restore(ps);
        return SYSERR;
    }

    if (bsm_tab[source].bs_npages != -1 && npages > bsm_tab[source].bs_npages) {
        /* Do not allow a larger mapping than existing allocation */
        kprintf("bsm_map: pid %d requested %d pages > existing %d for store %d\n",
                pid, npages, bsm_tab[source].bs_npages, source);
        restore(ps);
        return SYSERR;
    }

    if (bsm_tab[source].bs_pid[pid] == 0) {
        bsm_tab[source].bs_pid[pid] = 1;
		bsm_tab[source].bs_total_process_in += 1;
    }
    bsm_tab[source].bs_vpno[pid] = vpno;

	if (bsm_tab[source].bs_npages == -1) {
	    bsm_tab[source].bs_npages = npages;
    }
    // kprintf("bsm_map: pid %d mapped vpno %d npages %d to store %d (status=%d, total=%d, vheap=%d)\n",
    //         pid, vpno, npages, source, bsm_tab[source].bs_status,
    //         bsm_tab[source].bs_total_process_in, bsm_tab[source].bs_vheap);
	restore(ps);


    return OK;
}


/*-------------------------------------------------------------------------
 * bsm_unmap - delete the mapping from bsm_tab that corresponds to the 
 * given pid, vpno pair.
 * Find the virtual page vpno, within the virtual memory of process pid
 * V
 *-------------------------------------------------------------------------
 */
SYSCALL bsm_unmap(int pid, int vpno)
{
    STATWORD ps;
    disable(ps);
    // Iterate the 8 backing store ID's in the bsm_tab[]. 
    // Find which backing_store holds the virtual-pages starting from 'vpno', in the virtual memory of process 'pid'
	for(int i=0;i<8; i++){
 		//  kprintf("\n\n\nTesting -----bsm.c - bsm_unmap() ------ pid = %d, bs_vpno = %d \n\n\n", pid, bsm_tab[i].bs_vpno[pid]);

		if(bsm_tab[i].bs_pid[pid] && bsm_tab[i].bs_vpno[pid] != -1 &&
		    vpno >= bsm_tab[i].bs_vpno[pid] && vpno < bsm_tab[i].bs_vpno[pid] + bsm_tab[i].bs_npages){
		    
		    int base = bsm_tab[i].bs_vpno[pid];
		    int npages = bsm_tab[i].bs_npages;
			
			for(int j=0; j < NFRAMES; j++){
		        if(frm_tab[j].fr_pid == pid && frm_tab[j].fr_type == FR_PAGE &&
		           frm_tab[j].fr_vpno >= base && frm_tab[j].fr_vpno < base + npages){
			    free_frm(j);
			}
		    }
			bsm_tab[i].bs_pid[pid] = 0;
			bsm_tab[i].bs_vpno[pid] = -1;
			
			bsm_tab[i].bs_total_process_in = bsm_tab[i].bs_total_process_in - 1;

			if(!bsm_tab[i].bs_total_process_in){
				bsm_tab[i].bs_npages = -1;
				free_bsm(i);
			}
			restore(ps);
			return OK;
		}
	}
	restore(ps);
	return SYSERR;	
}