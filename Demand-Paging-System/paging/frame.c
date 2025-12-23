/* frame.c - manage physical frames */
#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <paging.h>



// Global variables for circular que for second chance algorithm
int sc_que[NFRAMES];
int sc_head = 0;  // Points to the oldest element in the sc_queue
int sc_tail = 0;  // Points to the next position into which we write the newest element in the sc_que
int sc_size = 0;

int init_sc_que()
{
  for (int i=0; i<NFRAMES; i++)
  {
    sc_que[i] = -1;
  }

  return OK;
}

int insert_into_sc_que(int frame_number)
{
  // Add frame_number into the sc_tail position in the sc_que
  // Circular increment sc_tail
  sc_que[sc_tail] = frame_number;
  sc_tail = (sc_tail + 1) % NFRAMES;

  // Increase the sc_size after adding a new frame in the queue, as long as the sc_size is lesser than maximum number of elements possible in the queue
  if (sc_size < NFRAMES)
  {
    sc_size++;
  }

  // --- MOVE HEAD ---
  // If sc_size = NFRAMES, that means we have written at the last element in the sc_que. 
  // Everything after, we are overwriting old elements.
  // sc_tail will now point to the que element after the overwritten old head
  // So move the sc_head to the next element (the actual oldest element now, because the previous oldest element was overwritten by the newest element)
  else
  {
    sc_head = sc_tail;
  }

  return OK;
}

// Select a victim frame using the Second-Chance (SC) algorithm from the circular que.
// Walks the circular queue starting at sc_head up to sc_size entries:
// - If a frame's PTE accessed bit (pt_acc) is 1, clear it and skip (second chance).
// - If pt_acc is 0, choose that frame as the victim and advance sc_head.
int find_sc_victim_frame()
{
  int victim_frame = -1;

  // First chance: walk the queue once clearing pt_acc where needed. Iterate circularly for sc_size number of steps in the sc_que
  // Go circularly through the sc_que, for sc_size number of steps
  int scanned = 0;
  int sc_pointer = sc_head;
  while (scanned < sc_size)
  {
    int curr_frame = sc_que[sc_pointer];
    int vp_num_in_frame = frm_tab[curr_frame].fr_vpno;  // Get the virtual page number (like 4096, 4097, ...) that is held in the frame curr_frame 
    int pid = frm_tab[curr_frame].fr_pid;  // Process ID

    pd_t* pd_entry;
    pt_t* pt_entry;

    // Error case: Invalid entry in the sc que. Update the pointer even if it is invalid
    if (get_page_table_and_page_directory(pid, vp_num_in_frame, &pd_entry, &pt_entry) == SYSERR)
    {
      kprintf("ERROR: find_sc_victim_frame: Frame unavailable \n");
      sc_pointer = (sc_pointer + 1) % NFRAMES;
      scanned++;  // Update scan count here specifically because we use continue below
      continue;
    }

    // If access is marked as 1, change it to 0.
    if (pt_entry->pt_acc == 1)
    {
      pt_entry->pt_acc = 0;
    }

    // If access is 0, just choose this as victim frame
    else
    {
      victim_frame = curr_frame;
      sc_head = (sc_pointer + 1) % NFRAMES;  // advance the head to the next slot. Advance the queue's head to the slot immediately after the victim you just chose. Because sc_head always points to the "next candidate" in the circular queue, once you remove victim_frame, update it to the next frame
      sc_size = (sc_size > 0) ? sc_size - 1 : 0;  // Update sc_size, since you remove one element from the sc_queu
      return victim_frame;
    }

    sc_pointer = (sc_pointer + 1) % NFRAMES;    // Update sc_pointer
    scanned++;  // Increase scan count
  }


  // Second chance: everyone now has pt_acc == 0, pick next frame
  scanned = 0;
  sc_pointer = sc_head;
  while (scanned < sc_size)
  {
    int curr_frame = sc_que[sc_pointer];
    int vp_num_in_frame = frm_tab[curr_frame].fr_vpno;  // Get the virtual page number (like 4096, 4097, ...) that is held in the frame curr_frame 
    int pid = frm_tab[curr_frame].fr_pid;  // Process ID

    pd_t* pd_entry;
    pt_t* pt_entry;

    // Error case: Invalid entry in the sc que. Update the pointer even if it is invalid
    if (get_page_table_and_page_directory(pid, vp_num_in_frame, &pd_entry, &pt_entry) == SYSERR)
    {
      kprintf("ERROR: find_sc_victim_frame: Frame unavailable \n");
      sc_pointer = (sc_pointer + 1) % NFRAMES;
      scanned++;  // Update scan count here specifically because we use continue below
      continue;
    }

    // If access is marked as 1, change it to 0.
    if (pt_entry->pt_acc == 1)
    {
      pt_entry->pt_acc = 0;
    }

    // If access is 0, just choose this as victim frame
    else
    {
      victim_frame = curr_frame;
      sc_head = (sc_pointer + 1) % NFRAMES;  // advance the head to the next slot. Advance the queue's head to the slot immediately after the victim you just chose. Because sc_head always points to the "next candidate" in the circular queue, once you remove victim_frame, update it to the next frame
      sc_size = (sc_size > 0) ? sc_size - 1 : 0;  // Update sc_size, since you remove one element from the sc_queu
      return victim_frame;
    }

    sc_pointer = (sc_pointer + 1) % NFRAMES;    // Update sc_pointer
    scanned++;  // Increase scan count
  }


  return SYSERR;

}

// HELPER FUNCTION: Take the virtual page number of a virtual page (like 4096, 4097, ..) in the virtual space of the process pid and get the page directory entry and page table entry, of that page
// The pd_t* pd_entry is stored in *(out_pd_entry)
// The pt_t* pt_entry is stored in *(out_pt_entry)
int get_page_table_and_page_directory(int pid, int virtual_page_num, pd_t** out_pd_entry, pt_t** out_pt_entry)
{
  // a is the byte address of the first byte of the virtual page vp
  int a = virtual_page_num * NBPG;  // Because each page has NBPG bytes, the byte address of page number vp is vp * NBPG

  // ----- Access the page table containing the page, which was in the frame that was evicted. In this page table, mark the entry corresponding to this page as absent --------
  // --- Translate the virtual page address of the page in the frame, and find its page table. This page table will have the record of the page in the frame ----
  // In the page table, access the entry of the page that we deleted in the frame, and mark it as not present.
  // Use virt_addr_t structure to access components
  virt_addr_t* addr = (virt_addr_t*)&a;
  int p = addr->pd_offset;  // Page directory index (bits 31-22)
  int q = addr->pt_offset;  // Page table index (bits 21-12)

  // Locate the owning process' page directory and table
  pd_t* pdbr = (pd_t *)(proctab[pid].pdbr);
  pd_t* pd_entry = pdbr + p;   // Page directory entry holding information of the required page table
  
  // Check if this page directory entry is present
  if(pd_entry->pd_pres == 0)
  {
    kprintf("get_frm error: page directory entry not present for pid %d\n", pid);
    return SYSERR;
  }

  pt_t* pt_base = (pt_t *)((pd_entry->pd_base) * NBPG);   // Base address of the page table
  pt_t* pt_entry = &pt_base[q]; // Get the q'th page in the p'th page table 

  *out_pd_entry = pd_entry;
  *out_pt_entry = pt_entry;

  return OK;
}

// HELPER FUNCTION: Write-back a victim frame's contents if its PTE is dirty.
// pid/virtual_page_num identify the evicted mapping
// victim_frame is the frame index we cleared and are are about to reuse, and pt_entry is the PTE we just cleared.
int write_back_if_dirty(int pid, int virtual_page_num, int victim_frame, pt_t* pt_entry)
{
  if (pt_entry->pt_dirty == 0)
  {
    return OK;
  }

  int backing_store = -1;
  int backing_store_page_num = -1;
  unsigned long vaddr = (unsigned long)virtual_page_num * (unsigned long)NBPG;

  if (bsm_lookup(pid, vaddr, &backing_store, &backing_store_page_num) == SYSERR)
  {
    kprintf("ERROR-get_frm: cannot find backing store for pid %d at vaddr 0x%08lx\n", pid, vaddr);
    kill(pid);
    return SYSERR;
  }

  char* victim_frame_addr = (char *)((FRAME0 + victim_frame) * NBPG);
  if (write_bs(victim_frame_addr, backing_store, backing_store_page_num) == SYSERR)
  {
    kprintf("ERROR-get_frm: write_bs failed for store %d page %d\n", backing_store, backing_store_page_num);
    return SYSERR;
  }

  pt_entry->pt_dirty = 0;
  return OK;
}

// HELPER FUNCTION: Mark the victim page as not present, flush TLB if needed, and update the reference count for the page-table frame.
int evict_page_and_update_its_page_table(int pid, int virtual_page_num,
                                         int victim_frame,
                                         pd_t* pd_entry,
                                         pt_t* pt_entry)
{
  // Mark the page as not present in the page table
  pt_entry->pt_pres = 0;

  // If the victim frame page belongs to the current process, invalidate the TLB entry for vp
  if (pid == currpid)
  {
    void* vaddr = (void*)(virtual_page_num * NBPG);
    asm volatile("invlpg (%0)" :: "r"(vaddr) : "memory");
  }

  // ---------- Find the frame that has the page table of the page that we just deleted. In the inverted page table, go to the entry for this frame and handle refcount ----------
  // Convert the PDE base to a frame-table index
  int pt_frame = (pd_entry->pd_base) - FRAME0;
  if (pt_frame < 0 || pt_frame >= NFRAMES)
  {
    kprintf("get_frm error: invalid page table frame index %d\n", pt_frame);
    return SYSERR;
  }

  // Decrement the reference count of the frame that holds the page table.
  if (frm_tab[pt_frame].fr_type == FR_TBL && frm_tab[pt_frame].fr_refcnt > 0)
  {
    frm_tab[pt_frame].fr_refcnt--;  // Reduce the refcount of the frame with the page table that recorded this page

    // If no entries remain in the page table, mark its PDE not-present.
    if (frm_tab[pt_frame].fr_refcnt == 0)
    {
      pd_entry->pd_pres = 0;
    }
  }

  return OK;
}

/*-------------------------------------------------------------------------
 * init_frm - initialize frm_tab (the inverted page table)
 *-------------------------------------------------------------------------
 */
SYSCALL init_frm()
{

  // Iterate all the 1024 frames in the inverted page table (All the pages in the frames section of the memory). NFRAMES from paging.h.
  // Initialize with dummy values
  for (int i=0; i<NFRAMES; i++)
  {
    frm_tab[i].fr_status = FRM_UNMAPPED;  // All these macros from paging.h
    frm_tab[i].fr_pid = -1;
    frm_tab[i].fr_vpno = -1;
    frm_tab[i].fr_refcnt = 0;
    frm_tab[i].fr_type = FR_PAGE; // Dummy
    frm_tab[i].fr_dirty = 0;
  }

  return OK;
}

/*-------------------------------------------------------------------------
 * get_frm - get a free frame according page replacement policy
 * 
 * out variables: avail
 * 
 * If a frame is available, return OK and set avail to the available frame.
 * 
 * If no frames are available, return SYSERR and set avail to any value or 
 * not set it at all, since callers should always check the return code prior 
 * to making use of out variables.
 *-------------------------------------------------------------------------
 */
SYSCALL get_frm(int* avail)
{
  // Iterate the 1024 entires of the frame table and look for free frame
  for (int i=0; i<NFRAMES; i++)
  {
    // If this frame is unallocated, set it as *avail and return
    if(frm_tab[i].fr_status == FRM_UNMAPPED)
    {
      *avail = i; // Might have to add 1024 to get the actual page number

      insert_into_sc_que(i);  // Insert the current chosen frame to the sc_que
      frm_tab[i].fr_status = FRM_MAPPED;  // Now mark the current frame as allotted

      return OK;
    }
  }
   
  // ----- No free frame. Have to remove an existing page.  ------
  int victim_frame = find_sc_victim_frame();   // Should return 0-1023 scale

  if (victim_frame == SYSERR)
  {
    kprintf("get_frm error: No victim frame returned\n");
    return SYSERR;
  }

  if (pr_debug_enabled) {
    kprintf("%d\n", victim_frame);
  }

  // --------------

  int pid = frm_tab[victim_frame].fr_pid;  // Process ID of the process to which the victim frame belongs to
  int vp = frm_tab[victim_frame].fr_vpno;   // Get the virtual page number held inside the victim frame number
  pd_t* pd_entry;   // Entry of the page table in the page directory
  pt_t* pt_entry;   // Entry of the page in the page table

  // ** HELPER FUNCTION: Get the page dirctory entry and page table entry and store in *pd_entry and *pd_entry **
  if ( get_page_table_and_page_directory(pid, vp, &pd_entry, &pt_entry) == SYSERR )   // Helper function get_page_table_and_page_directory()
  {
    kprintf("getfrm-error: Get page table and page directory failed \n");
    return SYSERR;
  }

  // ** HELPER FUNCTION: Mark the victim page as not present, flush TLB if needed, and update the reference count for the page-table frame. **
  if (evict_page_and_update_its_page_table(pid, vp, victim_frame, pd_entry, pt_entry) == SYSERR)
  {
    kprintf("getfrm-error: Evict page and update its page table failed\n");
    return SYSERR;
  }

  // ** HELPER FUNCTION: Check if the page that was evicted was dirty. If so write it to its appropriate backing store. **
  if (write_back_if_dirty(pid, vp, victim_frame, pt_entry) == SYSERR)
  {
    kprintf("getfrm-error: Cannot write back page\n");
    return SYSERR;
  }

  *avail = victim_frame;  // Set the output *avail as the victim_frame
  insert_into_sc_que(victim_frame);   // Re-insert the evicted frame to the sc_que. This is because this frame will be used by the new page
  
  return OK;
}

/*-------------------------------------------------------------------------
 * free_frm - free frame i
 *-------------------------------------------------------------------------
 */
SYSCALL free_frm(int i)
{
  if (i < 0 || i >= NFRAMES)
  {
    return SYSERR;
  }

  if (frm_tab[i].fr_status == FRM_UNMAPPED)
  {
    return OK;
  }

  /* Remove the frame from the SC queue if present */
  if (sc_size > 0)
  {
    int idx = sc_head;
    int scanned = 0;
    int found = 0;

    // Iterate the sc-que and check if the frame i is found. If found, idx will hold the index of the frame in the sc-queue
    while (scanned < sc_size)
    {
      if (sc_que[idx] == i)
      {
        found = 1;
        break;  // break here so that idx holds the element where the frame to be deleted is
      }

      idx = (idx + 1) % NFRAMES;
      scanned++;
    }

    if (found)
    {
      // shift every entry after idx , one unit to the left. (One slot towards the head. Basically you delete idx and move everything after it one slot to left)
      // Replace shift_idx with next, again and again
      int shift_idx = idx;
      for (int k = 0; k < sc_size - 1; k++)
      {
        int next = (shift_idx + 1) % NFRAMES;   // One slot to the right in the circular buffer fashion
        sc_que[shift_idx] = sc_que[next];
        shift_idx = next;
      }

      sc_size--;  // Reduce sc_size because you deleted a frame
      
      sc_tail = (sc_head + sc_size) % NFRAMES;    // Update sc_tail to point to the next stale entry

      // Case if you delete the last element in the sc-que
      if (sc_size == 0)
      {
        sc_head = 0;
        sc_tail = 0;
      }

      sc_que[sc_tail] = -1;   // Clear the stale entry
    }
  }

  // Update the values of the frame i in the frame table
  frm_tab[i].fr_status = FRM_UNMAPPED;
  frm_tab[i].fr_pid = -1;
  frm_tab[i].fr_vpno = -1;
  frm_tab[i].fr_refcnt = 0;
  frm_tab[i].fr_type = FR_PAGE;
  frm_tab[i].fr_dirty = 0;

  return OK;
}


