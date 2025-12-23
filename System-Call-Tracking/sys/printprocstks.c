#include <stdio.h>
#include <kernel.h>
#include <proc.h>
#include "lab0.h"

//In-line Funcion to read esp register and return the integer. Took from stacktrace.c
static inline unsigned long read_esp(void) {
    unsigned long v;
    __asm__ __volatile__("movl %%esp, %0" : "=r"(v));
    return v;
}

void printprocstks(int priority)
{
    // Iterate through all the entries in the proctab[] array (50 entries)
    for (int i=0; i < NPROC; i++)
    {
        struct pentry* curr_proctab = &proctab[i];  // A pointer to iterate through the pentry structs within the proctab table

        // If the current process is not free. Check its state. AND . Check if the current process has a higher porcess-priority than the input priority
        if (curr_proctab->pstate != '\002' && curr_proctab->pprio > priority)
        {
            int curr_stk_pointer;

            // If the process i is the currently executing process, then get the stack pointer from the ESP register
            if (i == currpid)
            {
                // Use In-line Funcion to read esp register and return the integer.
                curr_stk_pointer = read_esp();
            }

            // If the process i is not currently executing, then get the stack pointer from the pentry directly
            else
            {
                curr_stk_pointer = curr_proctab->pesp;
            }

            // Print all the process stack paramters
            kprintf("Process [%s]\n", curr_proctab->pname);
            kprintf("    pid: %d\n", i);
            kprintf("    priority: %d\n", curr_proctab->pprio);
            kprintf("    base: 0x%08x\n", curr_proctab->pbase);   // WORD is just typedef of INT
            kprintf("    limit: 0x%08x\n", curr_proctab->plimit);
            kprintf("    len: %d\n", curr_proctab->pstklen);
            kprintf("    pointer: 0x%08x\n", curr_stk_pointer);
            kprintf("\n");

        }
    }
}