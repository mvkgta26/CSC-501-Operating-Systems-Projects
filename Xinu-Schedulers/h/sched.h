#ifndef _sched_h_   // Header Guard, prevent redeclaration and redefinition errors when h file is included in multiple c files

#define _sched_h_
#define EXPDISTSCHED 1
#define LINUXSCHED 2
#define DEFAULTSCHEDULER 3

extern int sched_class; // Global variable that tracks the current scheduling class

void setschedclass(int sched_class);

int getschedclass();

int exp_sched();

int core_linux_scheduler();

#endif