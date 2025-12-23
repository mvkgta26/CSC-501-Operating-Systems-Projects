/* paging.h */

typedef unsigned int	 bsd_t;

/* Structure for a page directory entry */

typedef struct {

  unsigned int pd_pres	: 1;		/* page table present?		*/
  unsigned int pd_write : 1;		/* page is writable?		*/
  unsigned int pd_user	: 1;		/* is use level protection?	*/
  unsigned int pd_pwt	: 1;		/* write through cachine for pt?*/
  unsigned int pd_pcd	: 1;		/* cache disable for this pt?	*/
  unsigned int pd_acc	: 1;		/* page table was accessed?	*/
  unsigned int pd_mbz	: 1;		/* must be zero			*/
  unsigned int pd_fmb	: 1;		/* four MB pages?		*/
  unsigned int pd_global: 1;		/* global (ignored)		*/
  unsigned int pd_avail : 3;		/* for programmer's use		*/
  unsigned int pd_base	: 20;		/* location of page table?	*/
} pd_t;

/* Structure for a page table entry */

typedef struct {

  unsigned int pt_pres	: 1;		/* page is present?		*/
  unsigned int pt_write : 1;		/* page is writable?		*/
  unsigned int pt_user	: 1;		/* is use level protection?	*/
  unsigned int pt_pwt	: 1;		/* write through for this page? */
  unsigned int pt_pcd	: 1;		/* cache disable for this page? */
  unsigned int pt_acc	: 1;		/* page was accessed?: Whether this page in the page table has been read or written		*/
  unsigned int pt_dirty : 1;		/* page was written?		*/
  unsigned int pt_mbz	: 1;		/* must be zero			*/
  unsigned int pt_global: 1;		/* should be zero in 586	*/
  unsigned int pt_avail : 3;		/* for programmer's use		*/
  unsigned int pt_base	: 20;		/* location of page?		*/
} pt_t;

typedef struct{
  unsigned int pg_offset : 12;		/* page offset			*/
  unsigned int pt_offset : 10;		/* page table offset		*/
  unsigned int pd_offset : 10;		/* page directory offset	*/
} virt_addr_t;

typedef struct{
  int bs_status;			/* MAPPED or UNMAPPED		*/
  int bs_pid[NPROC];				/* process id using this slot   */
  int bs_vpno[NPROC];				/* starting virtual page number */
  int bs_npages;			/* number of pages in the store */
  int bs_sem;				/* semaphore mechanism ?	*/
  int bs_vheap;  /*field that is used to make sure if the memory created is a private heap or not - flag*/
  int bs_total_process_in; // so bsm can allow multiple process inside, so keeping a count to track would be useful to include.
 } bs_map_t;

typedef struct{
  int fr_status;			/* MAPPED or UNMAPPED: Frame is free and available for allocation		*/
  int fr_pid;				/* process id using this frame: Which pid uses the page directory or page table placed in this location  */
  unsigned int fr_vpno;				/* corresponding virtual page no: Which virtual page number is stored in this frame*/
  int fr_refcnt;			/* reference count: how many pages in this page table are present. Valid only if the fr_type is page table */
  int fr_type;				/* FR_DIR, FR_TBL, FR_PAGE : FR_PAGE(0): Data page, FR_TBL(1): Page table, FR_DIR(3): Page directory	*/
  int fr_dirty;       // Tracks whether data in this frame is modified. 0 = clean. 1 = dirty. 
 }fr_map_t;

// **** Declare: the backing store mappings of the currently active process
extern bs_map_t bsm_tab[];
// ***** Declare: the inverted page table used for page allocation and replacement
extern fr_map_t frm_tab[];

extern int pr_debug_enabled;
SYSCALL enable_pr_debug();
SYSCALL disable_pr_debug();

/* Prototypes for required API calls */
SYSCALL xmmap(int, bsd_t, int);
SYSCALL xunmap(int);

/* BSM functions: Backing store map SYSCALL functions. Defined in bsm.c */
SYSCALL bsm_map(int, int, int, int);
SYSCALL bsm_unmap(int, int);
SYSCALL bsm_lookup(int, unsigned long, int *, int *);
SYSCALL get_bsm(int*);
SYSCALL free_bsm(int);
SYSCALL init_bsm();

/* given calls for dealing with backing store */
int find_sc_victim_frame();
SYSCALL read_bs(char *, bsd_t, int);
SYSCALL write_bs(char *, bsd_t, int);

#define NBPG		4096	/* number of bytes per page	*/
#define FRAME0		1024	/* zero-th frame		*/
#define NFRAMES 	1024	/* number of frames		*/

#define BSM_UNMAPPED	0
#define BSM_MAPPED	1

#define BSM_SHARED	0
#define BSM_PRIV	1

#define FRM_UNMAPPED	0
#define FRM_MAPPED	1

#define FR_PAGE		0
#define FR_TBL		1
#define FR_DIR		2

#define SC 3
#define AGING 4

#define BACKING_STORE_BASE	0x00800000
#define BACKING_STORE_UNIT_SIZE 0x00100000
