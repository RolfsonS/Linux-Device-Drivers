/* A simple implementation for a character device driver. 
 *
 * After this has ran, see /proc/devices for the char dev "simon_driver". */

#include <linux/init.h>
#include <linux/module.h>
#include <linux/types.h>
#include <linux/kdev_t.h>
#include <linux/fs.h>

MODULE_LICENSE("GPL");

dev_t dev;
#define minor_nums 1u
#define driver_name "simon_driver"

/* fop decls. */
static ssize_t simon_read(struct file*, char __user*, size_t, loff_t*);
static ssize_t simon_write(struct file*, const char __user*, size_t, loff_t*);
int open simon_open(struct inode*, struct file*);

/* File operations for the simon_driver. */
struct file_operations simon_fops = {
	/* Cache performance based on ordering? */
	.owner = THIS_MODULE,
	.open = simon_open,
	.read = simon_read,
	.write = simon_write,
};

static int __init simon_init(void) {
	printk(KERN_ALERT "Starting Driver!\n");

	/* Dynamically allocate a major number. */
	int result = alloc_chrdev_region(&dev, 0, minor_nums, driver_name);
	if(result < 0) {
		printk(KERN_WARNING "FAILED\n");
		return result;
	}

	int major = MAJOR(dev);
	int minor = MINOR(dev);
	printk(KERN_ALERT "MAJOR: %d, MINOR: %d\n", major, minor);

	return 0;
}

static void __exit simon_exit(void) {
	printk(KERN_ALERT "GOODBYE\n");

	/* Unregister the devices that we allocated. */
	unregister_chrdev_region(dev, minor_nums);
}

module_init(simon_init);
module_exit(simon_exit);
