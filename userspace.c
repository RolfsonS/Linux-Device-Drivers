/* Userspace program to open, read, write, and close the char dev driver I 
 * am currently working on. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main() {
	char *buff = malloc(256);
	int sd = open("/dev/simon_driver", O_RDWR);
	if(sd < 0) {
		printf("Error opening file \n");
		return 1;
	}

	/* Copy contents to buff, and display first 16.
	 * Should be all 0's due to kzalloc call in kernel. */
	read(sd, buff, 256);
	printf("READ 1: ------------\n");
	for(size_t i = 0; i < 16; i++) {
		printf("0x%x\n", *(buff+ i));
	}

	/* Write some stuff and read it. */
	for(size_t i = 0; i < 16; i++) {
		*(buff + i) = i;
	}
	write(sd, buff, 16);
	read(sd, buff, 16);
	printf("READ 2: ------------\n");
	for(size_t i = 0; i < 16; i++) {
		printf("0x%x\n", *(buff + i));
	}
	
	close(sd);
	free(buff);
	return 0;
}

