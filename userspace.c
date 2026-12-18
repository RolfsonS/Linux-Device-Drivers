/* Userspace program to open, read, write, and close the char dev driver I 
 * am currently working on. 
 *
 * This should block on the first call to read() in main(), and uses poll() in the second part. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <linux/ioctl.h>
#include <sys/ioctl.h>
#include <poll.h>

/* IOCTL for this driver. */
#define SIMON_IOC_MAGIC 'x'
#define SIMON_IOTEST1 _IO(SIMON_IOC_MAGIC, 0)
#define SIMON_IOTEST2 _IO(SIMON_IOC_MAGIC, 1)

/* For testing polling outside of main. */
void test_poll(void);

int main() {
 	char *buff = (char*) malloc(256);
	int sd = open("/dev/simon_driver", O_RDWR);
	if(sd < 0) {
		printf("Error opening file \n");
		return 1;
	}

	/* Copy contents to buff, and display first 16.
	 * Should be all 0's due to kzalloc call in kernel. */
	if(read(sd, buff, 256) < 0) {
		printf("Error reading file\n");
		return 2;
	}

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

	/* Test our ioctl commands. */
	ioctl(sd, SIMON_IOTEST1);
	ioctl(sd, SIMON_IOTEST2);

	close(sd);
	free(buff);

	test_poll();
	return 0;
}



void test_poll() {
	struct pollfd *pfd = (struct pollfd*) 
		malloc(sizeof(struct pollfd));
	/* Reopen the file descriptor, but wait for the poll. */
	int sd = open("dev/simon_driver", O_RDWR);
	pfd -> fd = sd;
	pfd -> events = POLLIN;

	printf("Before POLL\n");
	int ready = poll(pfd, 1, -1);
	if(ready < 0) {
		printf("FAILED TO POLL\n");
		return;
	}
	if((pfd -> revents) & POLLIN) {
		printf("WORKED\n");
	}

	close(sd);
	free(pfd);
	return;
}










