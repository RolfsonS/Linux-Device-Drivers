/* A simple implementation for a character device driver. 
 *
 * After this has ran, see /proc/devices for the char dev "simon_driver".
 *
 * read() will read the contents of the entire buffer, starting from pos 0, 
 * until the last valid position. 
 *
 * write() continously writes to the same position, wrapping around to the start
 * of the buffer if required. 
 *
 * Also -- some work being done using /proc
 * The interface used in LDD3 was replaced with some other calls. 
 * /proc will be used for debugging until I figure out sysfs. */

#include <linux/init.h>
#include <linux/module.h>
#include <linux/types.h>
#include <linux/kdev_t.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/slab.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/ioctl.h>
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/poll.h>

MODULE_LICENSE("GPL");

dev_t dev;
#define minor_nums 1u
#define driver_name "simon_driver"
#define SIMON_SIZE 4096u

/* fop decls. */
static ssize_t simon_read(struct file*, char __user*, size_t, loff_t*);
static ssize_t simon_write(struct file*, const char __user*, size_t, loff_t*);
static int simon_open(struct inode*, struct file*);
static int simon_release(struct inode*, struct file*);
static long simon_unlocked_ioctl(struct file*, unsigned int, unsigned long);
static __poll_t simon_poll(struct file*, struct poll_table_struct*);

/* _simon_dev struct, only containes cdev info right now. */
struct _simon_dev {
	struct cdev cdev;
};
struct _simon_dev *simon_dev;
struct class *simon_class;
void *simon_buff;

/* File operations for the simon_driver.
 *
 * It seems like .ioctl was changed to .unlock_ioctl -- issues with the big kernel lock. */
struct file_operations simon_fops = {
	/* Cache performance based on ordering? */
	.owner = THIS_MODULE,
	.open = simon_open,
	.release = simon_release,
	.read = simon_read,
	.write = simon_write,
	.unlocked_ioctl = simon_unlocked_ioctl,
	.poll = simon_poll,
};

/* Decl for /proc show operation. */
static int simon_show(struct seq_file*, void*);

/* Command numbers for ioctl. 
 * See /Documenation/userspace-api/ioctl/ioctl-number.rst for free MAGIC.
 * 'x' seems to be free, so I will use it.
 *
 * These must also be redefined in US. */
#define SIMON_IOC_MAGIC 'x'

/* These will all just be different prints until functionality is added. */
#define SIMON_IOTEST1 _IO(SIMON_IOC_MAGIC, 0)
#define SIMON_IOTEST2 _IO(SIMON_IOC_MAGIC, 1)

/* Used for sleeping. */
static DECLARE_WAIT_QUEUE_HEAD(simon_queue);
static int simon_lock = 0;

static int __init simon_init(void) {
	printk(KERN_ALERT "Starting Driver!\n");

	/* Dynamically allocate a major number. */
	int result = alloc_chrdev_region(&dev, 0, minor_nums, driver_name);
	if(result < 0) {
		printk(KERN_WARNING "Failed to allocate chrdev region.\n");
		return result;
	}

	/* Obtain the dyncamically allocated major and minor numbers. */
	int major = MAJOR(dev);
	int minor = MINOR(dev);
	printk(KERN_ALERT "MAJOR: %d, MINOR: %d\n", major, minor);

	/* Register the chrdev.
	 * I guess it used to be the case register_chrdev was called, but kernel maintained 
	 * the struct the entire time (on top of other issues). */
	simon_dev = (struct _simon_dev *) kzalloc(sizeof(struct _simon_dev), GFP_KERNEL);
	cdev_init(&simon_dev -> cdev, &simon_fops);
	simon_dev -> cdev.owner = THIS_MODULE;
	int err = cdev_add(&simon_dev -> cdev, dev, minor_nums);
	if(err < 0) {
		printk(KERN_WARNING "Failed to add cdev. \n");
		return err;
	}

	/* Class is a higher level view of a device. 
	 * The kernel is some black magic wow. */
	simon_class = class_create(driver_name);
	device_create(simon_class, NULL, dev, NULL, driver_name);

	/* Also, alloc 4 KB of memory for data. */
	simon_buff = kzalloc(SIMON_SIZE, GFP_KERNEL);
	
	/* Add to the /proc directory. 
	 * takes (name, mode, parent, show), is a macro, and expands to 
	 * proc_create_single_data()! */
	proc_create_single("simon_info", 0444, NULL, simon_show);

	return 0;
}

static void __exit simon_exit(void) {
	printk(KERN_ALERT "GOODBYE\n");

	/* Destroy the class and delete the device. */
	device_destroy(simon_class, dev);
	class_destroy(simon_class);
	cdev_del(&simon_dev -> cdev);

	/* Unregister the devices that we allocated. */
	unregister_chrdev_region(dev, minor_nums);

	/* Free the memory we alloc'd. */
	kfree(simon_dev);
	kfree(simon_buff);

	/* Remove the /proc entry. */
	remove_proc_entry("simon_info", NULL);
}

int simon_open(struct inode *inode, struct file *filp) {
	/* Write to indicate we are opening the file. */
	struct _simon_dev *sd;
	sd = container_of(inode -> i_cdev, struct _simon_dev, cdev);
	
	/* Set the filp private data field to sd. 
	 * This makes it easier to access this field in the future. */
	filp -> private_data = sd;
	printk(KERN_WARNING "OPENING SIMON_DEV\n");

	return 0;
}

int simon_release(struct inode *inode, struct file *filp) {
	printk(KERN_WARNING "RELEASING");
	return 0;
}

/* For both methods, filp is the file pointer and count is the size 
 * of the data requested. 
 *
 * buff argument points to the user buffer holding the data.
 *
 * Never sleep while running in an atomic context. 
 *
 * Potentially add block/non-blocking here as well, provided by flags in open,
 * and accesses in a filp field. */
static ssize_t simon_read(struct file *filp, char __user *buff,
		size_t count, loff_t *f_pos) {
	printk(KERN_WARNING "READING!\n");
	ssize_t retval = 0;

	/* Check to see if there is nothing left to read in the buffer.
	 * Returning 0 to US tells the calling program to stop. */
	if(*f_pos >= SIMON_SIZE) {
		goto out;
	}

	/* If f_pos == 0, nothing has been written, so sleep. */
	if(!*f_pos) {
		printk(KERN_WARNING "process %i (%s) going to sleep\n",
			current -> pid, current -> comm);
		wait_event_interruptible(simon_queue, simon_lock != 0);
		simon_lock = 1;
	}

	/* For reading, always just read from the start of the buffer.
	 * There is a subtle bug here.
	 * We also read the full buffer -- lots to work out between read/write. */
	if(copy_to_user(buff, simon_buff, count)) {
		retval = -EFAULT;
		goto out;
	}
	*f_pos += count;
	retval = count;
out:
	printk("offp: %lld\n", *f_pos);
	return retval;
}

static ssize_t simon_write(struct file *filp, const char __user *buff,
		size_t count, loff_t *f_pos) {
	printk(KERN_WARNING "WRITING!\n");
	ssize_t retval = 0;
	size_t local_count = count;

	/* Continuously overlap the buffer. */
	while(local_count) {
		/* Just copy to buffer right now, do not update the offset. */
		if(local_count >= SIMON_SIZE) {
			if(copy_from_user(simon_buff, buff, SIMON_SIZE)) {
				retval = -EFAULT;
				goto out;
			}
			local_count -= SIMON_SIZE;
			continue;
		}
		if(copy_from_user(simon_buff, buff, local_count)) {
			retval = -EFAULT;
			goto out;
		}
		break;
	}
	retval = count;

	/* Wake up the sleeping reads. 
	 * This also kinda sucks and will be performed by 
	 * everything that does a read. */
	printk(KERN_WARNING "process %i (%s) waking readers!\n",
			current -> pid, current -> comm);
	simon_lock = 1;
	wake_up_interruptible(&simon_queue);
out:
	return retval;
}

/* If this is extended -- reasoning about restricted operations and access control. 
 * For now, simple printing works fine. */
static long simon_unlocked_ioctl(struct file *filp, unsigned int cmd, unsigned long arg) {
	switch(cmd) {
		case SIMON_IOTEST1:
			printk("IO test 1\n");
			break;

		case SIMON_IOTEST2:
			printk("IO test 2\n");
			break;

		default:	
			return -ENOTTY;
	}
	return 0;
}

static int simon_show(struct seq_file *s, void *v) {
	seq_printf(s, "Buffer size: %d\n", SIMON_SIZE);
	return 0;
}

static __poll_t simon_poll(struct file *filp, struct poll_table_struct *wait) {
	unsigned int mask = 0;
	
	/* Add to wait queue? */
	printk(KERN_WARNING "Before sleep for %i (%s) \n",
			current -> pid, current -> comm);
	poll_wait(filp, &simon_queue, wait);
	printk(KERN_WARNING "After sleep for %i (%s) \n",
			current -> pid, current -> comm);
	if(filp -> f_pos > 0) {
		mask |= POLLIN;
	}
	return mask;
}

/* Notes-----
 * What I have discovered is that most of the common bash commands call there own open/close calls. 
 * This means that a new struct file is created in every instance. So, ensure userspace gets its expected values
 * from the driver. For example, I wanted to read() this driver and always return the full buffer. However, this 
 * becomes hard, as we eventually have to return 0 indicating EOF. 
 *
 * Let userspace handle that stuff. As each new bash command gets a new filp, f_pos also resets. So my idea of
 * maintaining a global state across different commands is possible, but is not feasible due to the contract with US. */


module_init(simon_init);
module_exit(simon_exit);






