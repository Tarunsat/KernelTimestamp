// user_iface.c
#include <linux/module.h>

#define MODULE_NAME "ktimer"
#define CLASS_NAME "ktimer_class" 
#define DEVICE_NAME "ktimer_device"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Tarun");
MODULE_DESCRIPTION("ktimer module");

dev_t dev_num; /*stores major and minor number*/
struct cdev cdev; /*character device structure*/
struct file_operations *fops; /*file operations structure*/
struct class *ktimer_class; /*class structure*/
struct device *ktimer_device; /*device structure*/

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
    ret = cdev_init(&cdev,fops);
    if(ret)
    {
        pr_err("Failed to initialize cdev\n");
        goto free_dev_num;
    }
    cdev.owner = THIS_MODULE;

    /*Add cdev to the system*/
    ret = cdev_add(&cdev,dev_num,1);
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

    pr_info("ktimer module loaded\n");
    return 0;

free_dev_num:
    unregister_chrdev_region(dev_num,1);
    return ret;

free_cdev:
    cdev_del(&cdev);
    goto free_dev_num;

free_class:
    class_destroy(ktimer_class);
    goto free_cdev;

free_device:
    device_destroy(ktimer_class,dev_num);
    goto free_class;
}

/*Module exit function*/
static void __exit ktimer_exit(void)
{
    device_destroy(ktimer_class,dev_num);
    class_destroy(ktimer_class);
    cdev_del(&cdev);
    unregister_chrdev_region(dev_num,1);
    
    pr_info("ktimer module unloaded\n");
}

module_init(ktimer_init);
module_exit(ktimer_exit);

