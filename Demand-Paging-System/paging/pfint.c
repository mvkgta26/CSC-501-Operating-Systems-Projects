/* pfint.c - pfint */

#include <conf.h>
#include <kernel.h>
#include <i386.h>
#include <paging.h>
#include <proc.h>

/*-------------------------------------------------------------------------
 * pfint - paging fault ISR
 *-------------------------------------------------------------------------
 */
SYSCALL pfint()
{
    STATWORD ps;
    disable(ps);

    unsigned long fault_vir_add = read_cr2();  // CR2 holds faulting virtual address
    virt_addr_t *virtual_add = (virt_addr_t *)&fault_vir_add;

    unsigned int virtual_pd_offset = virtual_add->pd_offset;
    unsigned int virtual_pt_offset = virtual_add->pt_offset;

    unsigned long pdbr = proctab[currpid].pdbr;
    pd_t *page_directory_entry = (pd_t *)(pdbr + virtual_pd_offset * sizeof(pd_t));
    pt_t *page_table_entry;

    int new_frame_ptbl, new_frame_page;
    int bs_id, pageth;
    int i;

    /* CASE 1: Page table itself not present → allocate one */
    if (!page_directory_entry->pd_pres)
    {
           if (get_frm(&new_frame_ptbl) == SYSERR) {
            kprintf("pfint: no free frame for page table!\n");
            kill(currpid);
            restore(ps);
            return SYSERR;
        }
        page_table_entry = (pt_t *)((FRAME0 + new_frame_ptbl) * NBPG);

        for (i = 0; i < 1024; i++)
        {
            page_table_entry[i].pt_pres = 0;
            page_table_entry[i].pt_write = 0;
            page_table_entry[i].pt_user = 0;
            page_table_entry[i].pt_pwt = 0;
            page_table_entry[i].pt_pcd = 0;
            page_table_entry[i].pt_acc = 0;
            page_table_entry[i].pt_dirty = 0;
            page_table_entry[i].pt_mbz = 0;
            page_table_entry[i].pt_global = 0;
            page_table_entry[i].pt_avail = 0;
            page_table_entry[i].pt_base = 0;
        }

        frm_tab[new_frame_ptbl].fr_status = FRM_MAPPED;
        frm_tab[new_frame_ptbl].fr_type = FR_TBL;
        frm_tab[new_frame_ptbl].fr_pid = currpid;

        page_directory_entry->pd_pres = 1;
        page_directory_entry->pd_write = 1;
        page_directory_entry->pd_user = 0;
        page_directory_entry->pd_pwt = 0;
        page_directory_entry->pd_pcd = 0;
        page_directory_entry->pd_acc = 0;
        page_directory_entry->pd_mbz = 0;
        page_directory_entry->pd_global = 0;
        page_directory_entry->pd_base = FRAME0 + new_frame_ptbl;
    }

    /* Locate the PT entry for the faulting page */
    page_table_entry = (pt_t *)((page_directory_entry->pd_base * NBPG) +
                               (virtual_pt_offset * sizeof(pt_t)));

    /* CASE 2: Page not present in memory → bring from backing store */
    if (!page_table_entry->pt_pres)
    {
        if (get_frm(&new_frame_page) == SYSERR) {
            kprintf("pfint: out of free frames for page!\n");
            kill(currpid);
            restore(ps);
            return SYSERR;
        }

        /* Debug: show who faulted and on which page */
        // {
        //     int fault_vpno = fault_vir_add / NBPG;
        //     kprintf("pfint dbg: currpid=%d vaddr=0x%08lx vpno=%d\n", currpid, fault_vir_add, fault_vpno);
        // }
        if (bsm_lookup(currpid, fault_vir_add, &bs_id, &pageth) == SYSERR) {
            unsigned int fault_vpno = (unsigned int)(fault_vir_add / NBPG);
            kprintf("pfint: no backing-store mapping for vaddr %08lx (pid=%d, vpno=%d)\n",
                   fault_vir_add, currpid, fault_vpno);
            /* Dump relevant bsm_tab state for this pid */
            // for (int s = 0; s < 8; s++) {
            //     kprintf("  store %d: status=%d pidflag=%d base=%d npages=%d vheap=%d total=%d\n",
            //             s,
            //             bsm_tab[s].bs_status,
            //             bsm_tab[s].bs_pid[currpid],
            //             bsm_tab[s].bs_vpno[currpid],
            //             bsm_tab[s].bs_npages,
            //             bsm_tab[s].bs_vheap,
            //             bsm_tab[s].bs_total_process_in);
            // }
            free_frm(new_frame_page);
            kill(currpid);
            restore(ps);
            return SYSERR;
        }

        /* Try to share an existing resident frame mapping the same (store, pageth) */
        {
            int shared_frame = -1;
            for (i = 0; i < NFRAMES; i++) {
                if (frm_tab[i].fr_status == FRM_MAPPED && frm_tab[i].fr_type == FR_PAGE) {
                    unsigned long other_vaddr = (unsigned long)frm_tab[i].fr_vpno * (unsigned long)NBPG;    // Virtual Address of page that this frame has inside it
                    int s2, p2;
                    if (bsm_lookup(frm_tab[i].fr_pid, other_vaddr, &s2, &p2) == OK) {
                        if (s2 == bs_id && p2 == pageth) {
                            shared_frame = i;
                            break;
                        }
                    }
                }
            }
            if (shared_frame >= 0) {
                /* Map to the existing frame and free the freshly allocated one */
                free_frm(new_frame_page);
                page_table_entry->pt_pres = 1;
                page_table_entry->pt_write = 1;
                page_table_entry->pt_base = FRAME0 + shared_frame;

                /* Increment reference count of the page table this entry belongs to */
                int pt_frame_num2 = page_directory_entry->pd_base;
                int pt_frame_index2 = pt_frame_num2 - FRAME0;
                frm_tab[pt_frame_index2].fr_refcnt++;

                write_cr3(pdbr);
                restore(ps);
                return OK;
            }
        }

        /* No shared frame found: proceed to allocate and load */
        insert_into_sc_que(new_frame_page);

        page_table_entry->pt_pres = 1;
        page_table_entry->pt_write = 1;
        page_table_entry->pt_base = FRAME0 + new_frame_page;

        frm_tab[new_frame_page].fr_status = FRM_MAPPED;
        frm_tab[new_frame_page].fr_pid = currpid;
        frm_tab[new_frame_page].fr_vpno = (unsigned int)(fault_vir_add / NBPG);
        frm_tab[new_frame_page].fr_type = FR_PAGE;

        /* Increment reference count of the page table this entry belongs to */
        int pt_frame_num = page_directory_entry->pd_base;
        int pt_frame_index = pt_frame_num - FRAME0;
        frm_tab[pt_frame_index].fr_refcnt++;

        /* Look up where this page lives in the backing store and load it */
         /* bring the page from backing store */
        if (read_bs((char *)((FRAME0 + new_frame_page) * NBPG),
                    bs_id, pageth) == SYSERR)
        {
            kprintf("pfint: read_bs failed for bs=%d page=%d\n", bs_id, pageth);
            free_frm(new_frame_page);
            kill(currpid);
            restore(ps);
            return SYSERR;
        }
    }

    write_cr3(pdbr);
    restore(ps);
    return OK;
}