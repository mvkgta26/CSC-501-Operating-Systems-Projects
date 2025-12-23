#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define OUTPUT_FILE_NAME "disk_defrag"
#define BOOT_BLOCK_SIZE 512
#define SUPER_BLOCK_SIZE 512
#define DATA_BLOCK_SIZE 512
#define N_DBLOCKS 10
#define N_IBLOCKS 4

// Data structures
struct superblock 
{
	int blocksize;
	int inode_offset;
	int data_offset;	// data_offset tells you where the data region begins, measured in blocks from the end of the superblock. 
	int swap_offset;
	int free_inode;
	int free_block;
};

struct inode 
{
	int next_inode;
	int protect;
	int nlink;
	int size;
	int uid;
	int gid;
	int ctime;
	int mtime;
	int atime;
	int dblocks[N_DBLOCKS];
	int iblocks[N_IBLOCKS];
	int i2block;
	int i3block;
};

struct file_info 
{
	int inode_num;			
	int num_blocks;			// Total number of data blocks this file uses (Have to count through indirect pointers too)
	int *old_data_blocks;	// An array that lists where the file's data blocks currently reside in the input disk image file
	int *new_data_blocks;	// An array that lists where the file's data blocks after the file defragmentation
};

// Disk image structure (wrapper for all disk data)
struct diskImage 
{
	unsigned char *buffer;	// Will hold the entire disk image byte by byte
	int size_of_disk_file;
	struct superblock sb;
	struct file_info* file_info_arr;	// An array of file_info objects. There is one file_info per unique inode, and each file_info for each file holds details about where the data blocks used to reside, and where they reside after defrag. 
	int num_files;
};

// Function declarations
void readDiskImage(FILE *in, struct diskImage *disk_image_in_memory);
struct diskImage *defragDiskImage(struct diskImage *disk_image_in_memory);
void writeDiskImage(FILE *out, struct diskImage *disk_image_in_memory);
void freeDiskImage(struct diskImage *disk_image_in_memory);

int main( int argc, char *argv[ ] )
{
	//Open the input file
	FILE* in;
	char* fileName = argv[ 1 ];
	in = fopen( fileName, "r" );	// Read the file and get the file descriptor

	//Check for errors opening the input file
	if ( !in )
	{
		printf("Error: could not open input disk file\n");
		return 1;   
	}

	//Disk image created from input file
	struct diskImage disk_image_in_memory;
	
	//Load a disk image from the input file
	readDiskImage( in, &disk_image_in_memory );
	fclose( in );

	//Defrag the disk image
	struct diskImage* defragged = defragDiskImage( &disk_image_in_memory );

	//Create an output file
	FILE *out = fopen( OUTPUT_FILE_NAME, "w+" );

	//Check for errors creating the output file
	if ( !out )
	{
		printf("Error: could not open output file\n");
		return 1;		
	}

	//Write defragged to an output file
	writeDiskImage( out, defragged );
	fclose( out );

	//Cleanup
	freeDiskImage( &disk_image_in_memory );
	freeDiskImage( defragged );
	free( defragged );
}

// Helper function for safely reading integers from buffer
int readIntAt(unsigned char *p)
{
	// Safely read 4-byte integer (handles endianness)
	// Read byte by byte
	return *(p+3) * 256 * 256 * 256 + *(p+2) * 256 * 256 + *(p+1) * 256 + *p;		// 256 = 2^8. Multiply by 2^8 to left shift by 8 bits / 1 byte. Multiply by 256 n times to left shift n bytes.
}

// Helper function for safely writing integers from buffer, following endianness
void writeIntAt(unsigned char *p, int value)
{
	p[0] = value & 0xFF;			// Write 0 byte
	p[1] = (value >> 8) & 0xFF;		// Write 1 byte
	p[2] = (value >> 16) & 0xFF;	// Write 2 byte
	p[3] = (value >> 24) & 0xFF;	// Write 3 byte
}

// Read the diskImage and load into memory on a diskImage data structure disk_image_in_memory
void readDiskImage(FILE* in, struct diskImage* disk_image_in_memory)
{
	int fd = fileno(in);	// Get the file descriptor, from the FILE* data structure
	
	// ** Step-1: Get file size using fstat **
	struct stat file_stat;
	
	// Get file size, also handle error
	if ( fstat(fd, &file_stat) == -1 )
	{
		printf("ERROR: Cannot read file size \n");
		return;
	}
	
	disk_image_in_memory->size_of_disk_file = file_stat.st_size;	// Store the file size in the struct disk_image_in_memory
	
	// ** Step-2: Allocate buffer and read entire disk image **
	unsigned char* buf = (unsigned char*) malloc(disk_image_in_memory->size_of_disk_file);
	
	size_t bytes_read = fread(buf, 1, disk_image_in_memory->size_of_disk_file, in);		// 1: Each element is 1 byte. Read size_of_disk_file number of elements from the input file using FILE* in
	
	// Error handling: If cannot read the input disk file
	if (bytes_read != disk_image_in_memory->size_of_disk_file)
	{
		printf("ERROR: Cannot read all the bytes in the file \n");
		free(buf);	// Free the memory allocated 
		return;
	}
	
	// Make the disk_image_in_memory->buffer as the buffer you just read
	disk_image_in_memory->buffer = buf;
	
	// ** Step-3: Parse superblock from buffer[512] , integer by integer, using readIntAt() helper function **
	struct superblock sb;
	unsigned char* superblock_start = &buf[512];
	sb.blocksize = readIntAt(superblock_start + 0 * sizeof(int));
	sb.inode_offset = readIntAt(superblock_start + 1 * sizeof(int));
	sb.data_offset = readIntAt(superblock_start + 2 * sizeof(int));
	sb.swap_offset = readIntAt(superblock_start + 3 * sizeof(int));
	sb.free_inode = readIntAt(superblock_start + 4 * sizeof(int));
	sb.free_block = readIntAt(superblock_start + 5 * sizeof(int));

	disk_image_in_memory->sb = sb;
	
	// ** Step-4: Calculate region boundaries (inode, data, swap). Boot and superblock togethor take the first 1024 bytes. All the offsets represent starting from byte 1024. **
	int inode_region_start = (BOOT_BLOCK_SIZE + SUPER_BLOCK_SIZE) + sb.inode_offset * sb.blocksize;		// Byte number of the first byte in the inode region in the disk-image.
	int data_region_start = (BOOT_BLOCK_SIZE + SUPER_BLOCK_SIZE) + sb.data_offset * sb.blocksize;	
	int swap_region_start = (BOOT_BLOCK_SIZE + SUPER_BLOCK_SIZE) + sb.swap_offset * sb.blocksize;
	int disk_end = disk_image_in_memory->size_of_disk_file;
	
	// ** Step-5: Count valid inodes (nlink != 0): that is, number of valid file_info_arr in use **
	// nlink is the inode's hard link count. It records how many directory entries point to that inode
	// If nlink > 0, it means the file is in use. There is alteast one directory entry that references it.
	struct inode * inode_region = (struct inode *) (buf + inode_region_start);	// Treat the inode region as an array of inodes
	
	int number_of_inodes = (data_region_start - inode_region_start) / sizeof(struct inode);		// The division acts like a floor division. So if there are some final trailing bytes that do not fit a struct, it is automatically ignored
	
	int number_of_files = 0;
	for (int i=0; i<number_of_inodes; i++)
	{
		if (inode_region[i].nlink > 0)
		{
			number_of_files++;
		}
		
	}
	
	disk_image_in_memory->num_files = number_of_files;
	
	// ** Step-6: Allocate file_info_arr array **
	disk_image_in_memory->file_info_arr = calloc(number_of_files, sizeof(struct file_info));
	
	
	// ** Step-7: For each valid inode: **
	//   - Read inode structure
	//   - Collect all blocks (direct + indirect + pointer blocks)
	//   - Store in file_info structure
	
	int file_counter = 0;	// Tracks how many live file entries we have stored so far

	// Iterate all the inodes
	for (int i=0; i<number_of_inodes; i++)
	{
		if (inode_region[i].nlink > 0)
		{
			struct inode curr_inode = inode_region[i];
			int number_of_bytes_in_file = curr_inode.size;
			// Number of data blocks pertaining to this inode
			int num_of_data_blocks = (number_of_bytes_in_file + sb.blocksize - 1) / sb.blocksize;		// Ceiling division to consider for extra trailing bytes after the last full DATA BLOCK
			int block_ptrs_per_block = sb.blocksize / sizeof(int);	// It is 128 in this case
			
			
			//disk_image_in_memory->file_info_arr[ptr] = curr_inode.dblocks[ptr];
			struct file_info curr_inode_file_info;
			
			curr_inode_file_info.inode_num = i;
			curr_inode_file_info.num_blocks = num_of_data_blocks;
			curr_inode_file_info.old_data_blocks = calloc(num_of_data_blocks, sizeof(int));		// Create an array with num_of_data_blocks int elements. Each element will hold the data block numbers in order.
			curr_inode_file_info.new_data_blocks = NULL;	// Not used in input image, set to NULL for safe freeing
			
			// N_DBLOCKS number of data blocks numbers from direct pointer
			// (N_IBLOCKS * 128) number of indirect data blocks. N_IBLOCKS number of indirect pointers to data blocks. 128 data blocks per each indirect pointers. 
			// (128 * 128 * 128) number of doubly indirect data blocks. 1 i2block, 128 doubly indirect pointers: 128 singly indirect pointers each: 128 dta block numbers each
			// (128 * 128 * 128 * 128) number of triply indirect data blocks. 1 i3block: 128 triply indirect pointers: 128 doubly indirect pointers each: 128 singly indirect pointers each: 128 data block numbers each 
			
			int ptr = 0;
			// Grab all the direct data blocks and store in the file_info_arr[] of the disk_image_in_memory
			//while ( (ptr < N_DBLOCKS) && (ptr < curr_inode_file_info.num_blocks) ).    *** (ptr < curr_inode_file_info.num_blocks) might not be necessary
			for (int i=0; (i < N_DBLOCKS) && (ptr < curr_inode_file_info.num_blocks) ; i++)
			{
				if ( curr_inode.dblocks[i] == -1 )
				{
					break;	
				}
				
				curr_inode_file_info.old_data_blocks[ptr] = curr_inode.dblocks[i];
				ptr++;
			}
			
			
			// We will have to use indirect pointers
			if (num_of_data_blocks > N_DBLOCKS)
			{
				// Iterate through all the block numbers pointed by the indirect blocks. Stop if all the num_blocks are iterated already.
				// Iterate all the indirect pointers in the iblocks[] array ** *** (ptr < curr_inode_file_info.num_blocks) might not be necessary
				for (int i=0; (i < N_IBLOCKS) && (ptr < curr_inode_file_info.num_blocks); i++)
				{
					// Indirect data block pointed to by the iblocks[i]
					int indirect_block_i = curr_inode.iblocks[i];
					
					// If the indirect pointer element is -1, that means it is invalid
					if (indirect_block_i == -1)
					{
						continue;
					}

					// Get the pointer to the data block with the indirect pointer array. Cast to integer so that you can iterate the integers within.
					int* indirect_data_block = (int*) (disk_image_in_memory->buffer + data_region_start + indirect_block_i * sb.blocksize);
					
					// Iterate the 128 data block numbers pointed to by the array indirect_block_i: *** (ptr < curr_inode_file_info.num_blocks) might not be necessary
					for (int j=0; (j < block_ptrs_per_block) && (ptr < curr_inode_file_info.num_blocks); j++)
					{
						int data_block_num = readIntAt( (unsigned char *) &indirect_data_block[j]);		// Jump integer by integer in the indirect data block. Cast the pointer to unsigned char* so that it can be passed to readIntAt() function
						
						// A data block used as an indirect pointer block will have -1 for all the unused pointers beyond file size. So break out of reading this data block with indirect pointers
						if (data_block_num == -1)
						{
							break;
						}
						
						curr_inode_file_info.old_data_blocks[ptr] = data_block_num;
						ptr++;	
					}
				}
			}
			
			// We will have to use doubly indirect pointers:  *****&& ( num_of_data_blocks > N_DBLOCKS + (N_IBLOCKS * block_ptrs_per_block) ) is this neeed??
			if ( (curr_inode.i2block != -1) && ( num_of_data_blocks > N_DBLOCKS + (N_IBLOCKS * block_ptrs_per_block) ) )
			{
				// Get the pointer to the data block with the doubly indirect pointer array. Cast to integer so that you can iterate the integers within.
				// //curr_inode.i2block is the data block number of the block with the doubly indirect pointers
				int* doubly_indirect_pointer_block = (int*) (disk_image_in_memory->buffer + data_region_start + curr_inode.i2block * sb.blocksize);
				
				// Iterate the 128 data block numbers pointed to by the array doubly_indirect_pointer_block: *** (ptr < curr_inode_file_info.num_blocks) might not be necessary
				for (int i=0; (i < block_ptrs_per_block) && (ptr < curr_inode_file_info.num_blocks); i++)
				{
					int singly_indirect_block_num = readIntAt( (unsigned char *) &doubly_indirect_pointer_block[i]);		// Jump integer by integer in the indirect data block. Cast the pointer to unsigned char* so that it can be passed to readIntAt() function
					
					// A data block used as an indirect pointer block will have -1 for all the unused pointers beyond file size. So break out of reading this data block with indirect pointers
					if (singly_indirect_block_num == -1)
					{
						break;
					}
					
					int* singly_indirect_pointer_block = (int*) (disk_image_in_memory->buffer + data_region_start + singly_indirect_block_num * sb.blocksize);

					// Iterate the 128 data block numbers pointed to by the array singly_indirect_pointer_block:
					for ( int j=0; (j < block_ptrs_per_block) && (ptr < curr_inode_file_info.num_blocks); j++ )
					{
						
						int data_block_num = readIntAt( (unsigned char *) &singly_indirect_pointer_block[j] );		// Jump integer by integer in the indirect data block. Cast the pointer to unsigned char* so that it can be passed to readIntAt() function
						
						// A data block used as an indirect pointer block will have -1 for all the unused pointers beyond file size. So break out of reading this data block with indirect pointers
						if (data_block_num == -1)
						{
							break;
						}
						
						curr_inode_file_info.old_data_blocks[ptr] = data_block_num;
						ptr++;
					}
				}
			}
			
			// We will have to use triply indirect pointers (i3block -> doubly indirect -> singly indirect -> data blocks)
			if ( (curr_inode.i3block != -1) && (num_of_data_blocks > N_DBLOCKS + (N_IBLOCKS * block_ptrs_per_block) + (block_ptrs_per_block * block_ptrs_per_block)) )
			{
				int *triply_indirect_pointer_block = (int *)(disk_image_in_memory->buffer + data_region_start + curr_inode.i3block * sb.blocksize);

				for (int i = 0; (i < block_ptrs_per_block) && (ptr < curr_inode_file_info.num_blocks); i++)
				{
					int doubly_indirect_block_num = readIntAt((unsigned char *) &triply_indirect_pointer_block[i]);

					if (doubly_indirect_block_num == -1)
					{
						break;
					}

					int *doubly_indirect_pointer_block = (int *)(disk_image_in_memory->buffer + data_region_start + doubly_indirect_block_num * sb.blocksize);

					for (int j = 0; (j < block_ptrs_per_block) && (ptr < curr_inode_file_info.num_blocks); j++)
					{
						int singly_indirect_block_num = readIntAt((unsigned char *) &doubly_indirect_pointer_block[j]);

						if (singly_indirect_block_num == -1)
						{
							break;
						}

						int *singly_indirect_pointer_block = (int *)(disk_image_in_memory->buffer + data_region_start + singly_indirect_block_num * sb.blocksize);

						for (int k = 0; (k < block_ptrs_per_block) && (ptr < curr_inode_file_info.num_blocks); k++)
						{
							int data_block_num = readIntAt((unsigned char *) &singly_indirect_pointer_block[k]);

							if (data_block_num == -1)
							{
								break;
							}

							curr_inode_file_info.old_data_blocks[ptr] = data_block_num;
							ptr++;
						}
					}
				}
			}

			// Store the file_info with the details of all the old data blocks for the current inode: in the disk_image_in_memory->file_info_arr[curr-inode]
			disk_image_in_memory->file_info_arr[file_counter++] = curr_inode_file_info;
		}
	}

}

// Take as input the diskImage &disk_image_in_memory . Use it to create output diskImage defrag_disk_image that will contain the image of the defragmented disk within.
struct diskImage *defragDiskImage(struct diskImage *disk_image_in_memory)
{
	// ** Step-1: Allocate new diskImage structure and output buffer. Copy necessary parameters from disk_image_in_memory to defrag_disk_image **
	struct diskImage *defrag_disk_image = calloc(1, sizeof(struct diskImage));
	defrag_disk_image->size_of_disk_file = disk_image_in_memory->size_of_disk_file;
	defrag_disk_image->buffer = (unsigned char *)malloc(defrag_disk_image->size_of_disk_file);
	defrag_disk_image->sb = disk_image_in_memory->sb;
	defrag_disk_image->num_files = disk_image_in_memory->num_files;

	// ALlocate memory for defrag_disk_image->file_info_arr
	if (defrag_disk_image->num_files > 0)
	{
		defrag_disk_image->file_info_arr = calloc(defrag_disk_image->num_files, sizeof(struct file_info));
	}

	// ** Step-2: Copy file_info_arr[] from input to output, except new_data_blocks[] in each file_info **
	// Iterate all the files in the disk
	for (int i = 0; i < defrag_disk_image->num_files; i++)
	{
		struct file_info* input_file_info = &disk_image_in_memory->file_info_arr[i];	// File info struct for current file in the input
		struct file_info* output_file_info = &defrag_disk_image->file_info_arr[i];		// File info struct for current file in the ouptut

		// Copy inode_num and num_blocks parameters from the input to the output file_info_arr
		output_file_info->inode_num = input_file_info->inode_num;
		output_file_info->num_blocks = input_file_info->num_blocks;

		// Allocate memory for old_data_blocks[] and new_data_blocks[] arrays in the output_file_info
		// Copy old_data_blocks[] from input_file_info to output_file_info
		if (input_file_info->num_blocks > 0)
		{
			output_file_info->old_data_blocks = calloc(output_file_info->num_blocks, sizeof(int));
			output_file_info->new_data_blocks = calloc(output_file_info->num_blocks, sizeof(int));

			// Copy old data blocks
			memcpy(output_file_info->old_data_blocks, input_file_info->old_data_blocks, sizeof(int) * input_file_info->num_blocks);
		}
	}
	
	// ** Step-3: Copy boot block (bytes 0-511) **
	memcpy(defrag_disk_image->buffer, disk_image_in_memory->buffer, BOOT_BLOCK_SIZE);
		
	// ** Step-4: Copy superblock (we'll update free_block after Step 5) **
	memcpy(defrag_disk_image->buffer + BOOT_BLOCK_SIZE, disk_image_in_memory->buffer + BOOT_BLOCK_SIZE, SUPER_BLOCK_SIZE);
	
	// ****** Calculate region boundaries (inode, data, swap). Boot and superblock togethor take the first 1024 bytes. All the offsets represent starting from 1024.
	int inode_region_start = (BOOT_BLOCK_SIZE + SUPER_BLOCK_SIZE) + defrag_disk_image->sb.inode_offset * defrag_disk_image->sb.blocksize;		// Byte number of the first byte in the inode region in the disk-image.
	int data_region_start = (BOOT_BLOCK_SIZE + SUPER_BLOCK_SIZE) + defrag_disk_image->sb.data_offset * defrag_disk_image->sb.blocksize;	
	int swap_region_start = (BOOT_BLOCK_SIZE + SUPER_BLOCK_SIZE) + defrag_disk_image->sb.swap_offset * defrag_disk_image->sb.blocksize;
	int block_ptrs_per_block = defrag_disk_image->sb.blocksize / sizeof(int);	// It is 128 in this case


	// ** Step-5: Copy the entire inode region from input to output disk image and Rewrite inode structs in the ouptut defrag disk image. **
	// Iterate each inode/file. Allocate block numbers on-the-fly using free_block_ptr.
	// Pointer blocks are allocated before the data blocks they point to.
	// Update the inode direct and indirect pointers to cover all the data blocks of this file.
	
	// Copy the entire inode region
	memcpy(defrag_disk_image->buffer + inode_region_start, disk_image_in_memory->buffer + inode_region_start, data_region_start - inode_region_start);
	
	int free_block_ptr = 0;		// To track free data block pointers across multiple files
	
	// Iterate all tracked files (each entry references its inode number)
	struct inode* inode_region = (struct inode *) (defrag_disk_image->buffer + inode_region_start);	// Treat the inode region as an array of inodes
	for (int file_idx = 0; file_idx < defrag_disk_image->num_files; file_idx++)
	{
		struct file_info *curr_file_info = &defrag_disk_image->file_info_arr[file_idx];
		struct inode *curr_inode = &inode_region[curr_file_info->inode_num];	 // Find the inode of the current file in the inode region

		// Reset/initialize the datablocks and indirect pointer to -1
		memset(curr_inode->dblocks, -1, sizeof(curr_inode->dblocks));
		memset(curr_inode->iblocks, -1, sizeof(curr_inode->iblocks));
		curr_inode->i2block = -1;
		curr_inode->i3block = -1;
		
		int data_idx = 0;  // Index into new_data_blocks[] for actual data blocks only, not indirect pointer blocks
		
		// Assign free data blocks to direct blocks in the inode of output disk image. In defrag_disk_image, record the allotted data block in curr_file_info->new_data_blocks[]
		for (int i = 0; (i < N_DBLOCKS) && (data_idx < curr_file_info->num_blocks); i++)
		{
			// Assign new data block numbers for the current file into inode->dblocks[]
			int block_num = free_block_ptr++;
			curr_inode->dblocks[i] = block_num;
			curr_file_info->new_data_blocks[data_idx++] = block_num;
		}
		
		// We will have to use indirect pointers
		if (curr_file_info->num_blocks > N_DBLOCKS)
		{
			for (int i = 0; (i < N_IBLOCKS) && (data_idx < curr_file_info->num_blocks); i++)
			{
				// Allocate data bock to pointer block first.
				int pointer_block_num = free_block_ptr++;
				curr_inode->iblocks[i] = pointer_block_num;		// Assign this next free data block number to curr_inode->iblocks[i] 
				
				// Get the address of the data block pointed to by the curr_inode->iblocks[i]
				unsigned char* pointer_block_addr = defrag_disk_image->buffer + data_region_start + pointer_block_num * defrag_disk_image->sb.blocksize;

				// In the data block pointed to by each of the indirect pointers, write the subsequent free data block numbers 
				int j = 0;
				for (; (j < block_ptrs_per_block) && (data_idx < curr_file_info->num_blocks); j++)
				{
					// Allocate data block
					int data_block_num = free_block_ptr++;
					writeIntAt(pointer_block_addr + j * sizeof(int), data_block_num);
					curr_file_info->new_data_blocks[data_idx++] = data_block_num;
				}

				// Pad remaining entries in this data block with -1
				for (; j < block_ptrs_per_block; j++)
				{
					writeIntAt(pointer_block_addr + j * sizeof(int), -1);
				}
			}
		}
		
		// We will have to use doubly indirect pointers:  
		if (curr_file_info->num_blocks > N_DBLOCKS + (N_IBLOCKS * block_ptrs_per_block))
		{
			// Allocate new data block to level0 block and assign its block number to inode's i2block
			int level0_block_num = free_block_ptr++;
			curr_inode->i2block = level0_block_num;
			// Get the address of the data block level0_block_num that is pointed to by i2block
			unsigned char* level0_block_addr = defrag_disk_image->buffer + data_region_start + level0_block_num * defrag_disk_image->sb.blocksize;

			// Allocate new data blocks for level1 data blocks. Write these data block numbers into level0 data block
			int i = 0;
			for (; (i < block_ptrs_per_block) && (data_idx < curr_file_info->num_blocks); i++)
			{
				int level1_block_num = free_block_ptr++;
				writeIntAt(level0_block_addr + i * sizeof(int), level1_block_num);
				
				// Get the address of the data block level1_block_num that is pointed to by level0_block[i]
				unsigned char* level1_block_addr = defrag_disk_image->buffer + data_region_start + level1_block_num * defrag_disk_image->sb.blocksize;
				
				// Allocate new data blocks for level2 data blocks. Write these data block numbers into level1 data block
				int j = 0;
				for (; (j < block_ptrs_per_block) && (data_idx < curr_file_info->num_blocks); j++)
				{
					int data_block_num = free_block_ptr++;
					writeIntAt(level1_block_addr + j * sizeof(int), data_block_num);
					curr_file_info->new_data_blocks[data_idx++] = data_block_num;
				}
				
				// Pad remaining entries in this level1 data block with -1
				for (; j < block_ptrs_per_block; j++)
				{
					writeIntAt(level1_block_addr + j * sizeof(int), -1);
				}
			}
			
			// Pad remaining entries in this level0 data block with -1
			for (; i < block_ptrs_per_block; i++)
			{
				writeIntAt(level0_block_addr + i * sizeof(int), -1);
			}
		}
		
		// We will have to use triply indirect pointers (i3block -> doubly indirect -> singly indirect -> data blocks)
		if (curr_file_info->num_blocks > N_DBLOCKS + (N_IBLOCKS * block_ptrs_per_block) + (block_ptrs_per_block * block_ptrs_per_block))
		{
			// Allocate level0 block and assign its block number to inode's i3block
			int lvl0_block_num = free_block_ptr++;
			curr_inode->i3block = lvl0_block_num;
			unsigned char *lvl0_block_addr = defrag_disk_image->buffer +		// Address of level0 data block
												data_region_start +
												lvl0_block_num * defrag_disk_image->sb.blocksize;

			// Allocate level1 block (points to level2 blocks).  Write level1 data block numbers into level0 data block
			int i = 0;
			for (; (i < block_ptrs_per_block) && (data_idx < curr_file_info->num_blocks); i++)
			{
				int lvl1_block_num = free_block_ptr++;
				writeIntAt(lvl0_block_addr + i * sizeof(int), lvl1_block_num);
				unsigned char *lvl1_block_addr = defrag_disk_image->buffer +	// Address of level1 data block
													data_region_start +
													lvl1_block_num * defrag_disk_image->sb.blocksize;

				// Allocate level2 block (points to actual data blocks). Write level2 data block numbers into level1 data block
				int j = 0;
				for (; (j < block_ptrs_per_block) && (data_idx < curr_file_info->num_blocks); j++)
				{
					int lvl2_block_num = free_block_ptr++;
					writeIntAt(lvl1_block_addr + j * sizeof(int), lvl2_block_num);
					unsigned char *lvl2_block_addr = defrag_disk_image->buffer +			// Address of level2 data block
														data_region_start +
														lvl2_block_num * defrag_disk_image->sb.blocksize;

					// Allocate data blocks and assign values in level2 block
					int k = 0;
					for (; (k < block_ptrs_per_block) && (data_idx < curr_file_info->num_blocks); k++)
					{
						int data_block_num = free_block_ptr++;
						writeIntAt(lvl2_block_addr + k * sizeof(int), data_block_num);
						curr_file_info->new_data_blocks[data_idx++] = data_block_num;
					}

					// Pad left over entries in level 2 data blocks with -1
					for (; k < block_ptrs_per_block; k++)
					{
						writeIntAt(lvl2_block_addr + k * sizeof(int), -1);
					}
				}
				
				// Pad left over entries in level 1 data blocks with -1
				for (; j < block_ptrs_per_block; j++)
				{
					writeIntAt(lvl1_block_addr + j * sizeof(int), -1);
				}
			}

			// Pad left over entries in level 0 data block with -1
			for (; i < block_ptrs_per_block; i++)
			{
				writeIntAt(lvl0_block_addr + i * sizeof(int), -1);
			}
		}
	}
	
	// Now update superblock with the correct free_block value
	// EDGE CASE : If no free blocks available, set sb.free_block = -1
	int total_data_blocks = (swap_region_start - data_region_start) / defrag_disk_image->sb.blocksize;
	if (free_block_ptr >= total_data_blocks)
	{
		defrag_disk_image->sb.free_block = -1;
	}
	else
	{
		defrag_disk_image->sb.free_block = free_block_ptr;
	}
	unsigned char *output_sb_region_start = defrag_disk_image->buffer + BOOT_BLOCK_SIZE;
	writeIntAt(output_sb_region_start + 5 * sizeof(int), defrag_disk_image->sb.free_block);
	
	
	// ** Step-6: Copy actual data region. Copy the data blocks with the actual data from the old image to the new image **
	// Iterate all the files in the disk
	for (int file_idx = 0; file_idx < defrag_disk_image->num_files; file_idx++)
	{
		struct file_info curr_file_info = defrag_disk_image->file_info_arr[file_idx];
		
		// Iterate all the data blocks in the file (Excluding pointer data blocks). Copy data block from old disk image to corresponding data block in the new disk image
		for (int i=0; i<curr_file_info.num_blocks; i++)
		{
			int old_block_num = curr_file_info.old_data_blocks[i];
			unsigned char* old_block_addr = disk_image_in_memory->buffer + data_region_start + old_block_num * defrag_disk_image->sb.blocksize;
			
			int new_block_num = curr_file_info.new_data_blocks[i];
			unsigned char* new_block_addr = defrag_disk_image->buffer + data_region_start + new_block_num * defrag_disk_image->sb.blocksize;
			
			memcpy(	new_block_addr, old_block_addr, defrag_disk_image->sb.blocksize);
		}
	}
	
	
	// ** Step-7: Build free block list (sorted, lowest to highest) **
	// Iterate all the subsequent free data blocks after all the previously allocated data blocks, and assign the next free block values. 
	for (int block_num = free_block_ptr; block_num < total_data_blocks; block_num++)
	{
		unsigned char* block_addr = defrag_disk_image->buffer + data_region_start + block_num * defrag_disk_image->sb.blocksize;
		
		// Zero out the entire block first
		memset(block_addr, 0, defrag_disk_image->sb.blocksize);
		
		// First 4 bytes point to next free block, or -1 if this is the last data block
		int next_free;
		if (block_num + 1 != total_data_blocks)
		{
			next_free = block_num + 1;
		}
		else
		{
			next_free = -1;
		}
		writeIntAt(block_addr, next_free);
	}
	
	// ** Step-8: Copy swap space **
	int swap_size_in_bytes = defrag_disk_image->size_of_disk_file - swap_region_start;
	memcpy(defrag_disk_image->buffer + swap_region_start, disk_image_in_memory->buffer + swap_region_start, swap_size_in_bytes);
	
	
	// ** Step-9: Return the output disk image **
	return defrag_disk_image;
}


// Write output disk image to a file
void writeDiskImage(FILE *out, struct diskImage *output_disk_image)
{
	//Write output buffer to file using fwrite()
	fwrite(output_disk_image->buffer, output_disk_image->size_of_disk_file, 1, out);
}

// Free up memory allocated for processing and defragmenting disk image
void freeDiskImage(struct diskImage *disk_image)
{
	//Free buffer
	if (disk_image->buffer)
	{
		free(disk_image->buffer);
	}
	
	//Free old_blocks and new_blocks arrays for each file in the disk image
	for (int i = 0; i < disk_image->num_files; i++)
	{
		// Get current file within the disk
		struct file_info *fi = &disk_image->file_info_arr[i];
		
		// Clear the data for the current file
		if (fi->old_data_blocks)
		{
			free(fi->old_data_blocks);
		}
		if (fi->new_data_blocks)
		{
			free(fi->new_data_blocks);
		}
	}
	
	//Free file_info_arr array
	if (disk_image->file_info_arr)
	{
		free(disk_image->file_info_arr);
	}
}