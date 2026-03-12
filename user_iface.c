// user_iface.c
#include <linux/module.h>
#include <linux/fs.h>      /* alloc_chrdev_region */
#include <linux/cdev.h>    /* struct cdev, cdev_init, cdev_add */
#include <linux/device.h>  /* class_create, device_create */

#define MODULE_NAME "ktimer"
#define CLASS_NAME "ktimer_class" 
#define DEVICE_NAME "ktimer_device"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Tarun");
MODULE_DESCRIPTION("ktimer module");

static dev_t dev_num; /*stores major and minor number*/
static struct cdev ktimer_cdev; /*character device structure*/
static struct class *ktimer_class; /*class structure*/
static struct device *ktimer_device; /*device structure*/

/*-------------------------------------------------------------*/
/*Interacting with /device/ktimer */
/*-------------------------------------------------------------*/

/*Opening device file*/
static int ktimer_open(struct inode *inode, struct file *file)
{
    pr_info("ktimer_open\n");
    return 0;
}

/*Closing device file*/
static int ktimer_release(struct inode *inode, struct file *file)
{
    pr_info("ktimer_release\n");
    return 0;
}

/*Reading from device file*/
static ssize_t ktimer_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
    pr_info("ktimer_read\n");
    return -ENOSYS;
}

/* Defining and initializing the fops file operation structure*/
static struct file_operations ktimer_fops =
{
    .owner = THIS_MODULE,
    .open = ktimer_open,
    .read = ktimer_read,
    .release = ktimer_release,
};
/*-------------------------------------------------------------*/

/*Module init function*/
static int __init ktimer_init(void)
{
    /*Create device number*/
    int ret = alloc_chrdev_region(&dev_num, 0, 1, MODULE_NAME);
    if(ret)
    {
        pr_err("Failed to allocate device number\n");
        return ret;
    }
    pr_info("Major:%d, Minor:%d",MAJOR(dev_num),MINOR(dev_num));

    /*Initialize cdev structure*/
    cdev_init(&ktimer_cdev,&ktimer_fops);
    ktimer_cdev.owner = THIS_MODULE;

    /*Add cdev to the system*/
    ret = cdev_add(&ktimer_cdev,dev_num,1);
    if(ret)
    {
        pr_err("Failed to add cdev\n");
        goto free_cdev;
    }

    /*Create class in sysfs (/sys/class/ktimer_class)*/
    ktimer_class = class_create(THIS_MODULE,CLASS_NAME);
    if(IS_ERR(ktimer_class))
    {
        pr_err("Failed to create class\n");
        goto free_cdev;
    }

    /*Create device in sysfs (/sys/class/ktimer_class/ktimer_device)*/
    /*Triggers udev to create /dev/ktimer_device*/
    ktimer_device = device_create(ktimer_class,NULL,dev_num,NULL,DEVICE_NAME);
    if(IS_ERR(ktimer_device))
    {
        pr_err("Failed to create device\n");
        goto free_class;
    }

    /*Register ldisc*/
    ret = ktimer_timestamp_init();
    if(ret)
    {
        pr_err("Failed to register ldisc\n");
        goto free_device;
    }

    pr_info("ktimer module loaded\n");
    return 0;

free_dev_num:
    unregister_chrdev_region(dev_num,1);
    return ret;

free_cdev:
    cdev_del(&ktimer_cdev);
    goto free_dev_num;

free_class:
    class_destroy(ktimer_class);
    goto free_cdev;

free_device:
    device_destroy(ktimer_class, dev_num);
    goto free_class;

}

/*Module exit function*/
static void __exit ktimer_exit(void)
{
    /*Unregister ldisc*/
    ktimer_timestamp_exit();

    device_destroy(ktimer_class,dev_num);
    class_destroy(ktimer_class);
    cdev_del(&ktimer_cdev);
    unregister_chrdev_region(dev_num,1);
    
    pr_info("ktimer module unloaded\n");
}

module_init(ktimer_init);
module_exit(ktimer_exit);

