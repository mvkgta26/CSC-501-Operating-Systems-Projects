#include "sched.h"
#include "kernel.h"

int sched_class = EXPDISTSCHED; // Global variable to set scheduling class

void setschedclass(int sched_class_input)
{
    sched_class = sched_class_input;

    if (sched_class == LINUXSCHED)
        resched();  // First run with main process
      
}

int getschedclass()
{
    return sched_class;
}