/* A simple implementation for a character device driver. 
 *
 * After this has ran, see /proc/devices for the char dev "simon_driver". */

#include <linux/init.h>
#include <linux/module.h>
#include <linux/types.h>
#include <linux/kdev_t.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/slab.h>
#include <linux/device.h>
#include <linux/uaccess.h>

MODULE_LICENSE("GPL");

dev_t dev;
#define minor_nums 1u
#define driver_name "simon_driver"

/* fop decls. */
static ssize_t simon_read(struct file*, char __user*, size_t, loff_t*);
static ssize_t simon_write(struct file*, const char __user*, size_t, loff_t*);
static int simon_open(struct inode*, struct file*);
static int simon_release(struct inode*, struct file*);

/* _simon_dev struct, only containes cdev info right now. */
struct _simon_dev {
	struct cdev cdev;
};
struct _simon_dev *simon_dev;
struct class *simon_class;
void *simon_buff;

/* File operations for the simon_driver. */
struct file_operations simon_fops = {
	/* Cache performance based on ordering? */
	.owner = THIS_MODULE,
	.open = simon_open,
	.release = simon_release,
	.read = simon_read,
	.write = simon_write,
};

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
}

int simon_open(struct inode *inode, struct file *filp) {
	/* Write to indicate we are opening the file. */
	struct _simon_dev *sd;
	sd = container_of(inode -> i_cdev, struct _simon_dev, cdev);
	
	/* Set the filp private data field to sd. 
	 * This makes it easier to access this field in the future. */
	filp -> private_data = sd;
	
	/* Also, alloc 4 KB of memory for data. */
	simon_buff = kzalloc(4096, GFP_KERNEL);

	printk(KERN_WARNING "OPENING SIMON_DEV\n");
	return 0;
}

int simon_release(struct inode *inode, struct file *filp) {
	printk(KERN_WARNING "RELEASING");

	/* Free our alloc'd memory. */
	kfree(simon_buff);
	return 0;
}

/* For both methods, filp is the file pointer and count is the size 
 * of the data requested. 
 *
 * buff argument points to the user buffer holding the data. */
static ssize_t simon_read(struct file *filp, char __user *buff,
		size_t count, loff_t *offp) {
	printk(KERN_WARNING "READING!\n");
	ssize_t retval = 0;

	/* TODO: In the case of no data, this should block. */
	
	/* For reading, always just read from the start of the buffer. */
	if(copy_to_user(buff, simon_buff, count)) {
		retval = -EFAULT;
		goto out;
	}
	retval = count;	
out:
	return retval;
}

static ssize_t simon_write(struct file *filp, const char __user *buff,
		size_t count, loff_t *offp) {
	printk(KERN_WARNING "WRITING!\n");
	ssize_t retval = 0;

	/* Just copy to buffer right now, do not update the offset. */
	if(copy_from_user(simon_buff, buff, count)) {
		retval = -EFAULT;
		goto out;
	}
	retval = count;	
out:
	return retval;
}

module_init(simon_init);
module_exit(simon_exit);





