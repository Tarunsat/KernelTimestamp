// user_iface.c
#include <linux/module.h>
#include <linux/fs.h>      /* alloc_chrdev_region */
#include <linux/cdev.h>    /* struct cdev, cdev_init, cdev_add */
#include <linux/device.h>  /* class_create, device_create */
#include "modbus_ts.h"       /* modbus_ts prototypes */

#define MODULE_NAME "Modbus_timestamp"
#define CLASS_NAME "Modbus_ts_class" 
#define DEVICE_NAME "Modbus_timestamp"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Tarun");
MODULE_DESCRIPTION("Modbus Timestamping Line Discipline and Device");

static dev_t dev_num; /*stores major and minor number*/
static struct cdev modbus_ts_cdev; /*character device structure*/
static struct class *modbus_ts_class; /*class structure*/
static struct device *modbus_ts_device; /*device structure*/

/*-------------------------------------------------------------*/
/*Interacting with /dev/Modbus_timestamp */
/*-------------------------------------------------------------*/

/*Opening device file*/
static int modbus_ts_open(struct inode *inode, struct file *file)
{
    pr_info("Modbus_ts_open\n");
    return 0;
}

/*Closing device file*/
static int modbus_ts_release(struct inode *inode, struct file *file)
{
    pr_info("Modbus_ts_release\n");
    return 0;
}

/*Reading from device file*/
static ssize_t modbus_ts_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
    pr_info("Modbus_ts_read\n");
    struct modbus_ts_record record;
    unsigned int copied;

    if(!g_priv)
    {
        pr_err("No data available\n");
        return -EAGAIN;
    }
    if(count < sizeof(struct modbus_ts_record))
    {
        pr_err("Not enough space in buffer\n");
        return -ENOSPC;
    }

    /* Block until a frame is available, unless O_NONBLOCK is set */
    if (kfifo_is_empty(&g_priv->data_kfifo)) {
        if (file->f_flags & O_NONBLOCK)
            return -EAGAIN;
        if (wait_event_interruptible(g_priv->read_wq,
                !kfifo_is_empty(&g_priv->data_kfifo)))
            return -ERESTARTSYS; /* interrupted by a signal */
    }

    copied = kfifo_out(&g_priv->data_kfifo,&record,1);/*Taking 1 frame at a time from kfifo*/
    if(!copied)
    {
        pr_err("No data available");
        return 0;
    }
    if(copy_to_user(buf,&record,sizeof(record)))
    {
        pr_err("Failed to copy data to user space");
        return -EFAULT;
    }
    return sizeof(struct modbus_ts_record);
}

/* Defining and initializing the fops file operation structure*/
static struct file_operations modbus_ts_fops =
{
    .owner = THIS_MODULE,
    .open = modbus_ts_open,
    .read = modbus_ts_read,
    .release = modbus_ts_release,
};
/*-------------------------------------------------------------*/

/*Module init function*/
static int __init modbus_ts_init(void)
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
    cdev_init(&modbus_ts_cdev,&modbus_ts_fops);
    modbus_ts_cdev.owner = THIS_MODULE;

    /*Add cdev to the system*/
    ret = cdev_add(&modbus_ts_cdev,dev_num,1);
    if(ret)
    {
        pr_err("Failed to add cdev\n");
        goto free_dev_num;
    }

    /*Create class in sysfs (/sys/class/Modbus_ts_class)*/
    modbus_ts_class = class_create(CLASS_NAME);
    if(IS_ERR(modbus_ts_class))
    {
        pr_err("Failed to create class\n");
        goto delete_cdev;
    }

    /*Create device in sysfs (/sys/class/Modbus_ts_class/Modbus_timestamp)*/
    /*Triggers udev to create /dev/Modbus_timestamp*/
    modbus_ts_device = device_create(modbus_ts_class,NULL,dev_num,NULL,DEVICE_NAME);
    if(IS_ERR(modbus_ts_device))
    {
        pr_err("Failed to create device\n");
        goto free_class;
    }

    /*Register ldisc*/
    ret = modbus_ts_timestamp_init();
    if(ret)
    {
        pr_err("Failed to register ldisc\n");
        goto free_device;
    }

    pr_info("Modbus_timestamp module loaded\n");
    return 0;

free_dev_num:
    unregister_chrdev_region(dev_num,1);
    return ret;

delete_cdev:
    cdev_del(&modbus_ts_cdev);
    goto free_dev_num;

free_class:
    class_destroy(modbus_ts_class);
    goto delete_cdev;

free_device:
    device_destroy(modbus_ts_class, dev_num);
    goto free_class;

}

/*Module exit function*/
static void __exit modbus_ts_exit(void)
{
    /*Unregister ldisc*/
    modbus_ts_timestamp_exit();

    device_destroy(modbus_ts_class,dev_num);
    class_destroy(modbus_ts_class);
    cdev_del(&modbus_ts_cdev);
    unregister_chrdev_region(dev_num,1);
    
    pr_info("Modbus_timestamp module unloaded\n");
}

module_init(modbus_ts_init);
module_exit(modbus_ts_exit);

