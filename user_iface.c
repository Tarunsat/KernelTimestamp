// user_iface.c
#include <linux/module.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Tarun");
MODULE_DESCRIPTION("ktimer module");

dev_t dev_num;
struct cdev cdev;
struct file_operations fops;
/*Module init function*/
static int __init ktimer_init(void)
{
    /*Create device number*/
    int ret = alloc_chrdev_region(&dev_num, 0, 1, "ktimer");
    if(ret)
    {
        pr_err("Failed to allocate device number\n");
        return ret;
    }
    pr_info("Major:%d, Minor:%d",MAJOR(dev_num),MINOR(dev_num));

    /*Initialize cdev structure*/
    ret = cdev_init(&cdev,&fops);
    if(ret)
    {
        pr_err("Failed to initialize cdev\n");
        goto free_dev_num;
    }

    /*Add cdev to the system*/
    ret = cdev_add(&cdev,dev_num,1);
    if(ret)
    {
        pr_err("Failed to add cdev\n");
        goto free_cdev;
    }


    pr_info("ktimer module loaded\n");
    return 0;

free_dev_num:
    unregister_chrdev_region(dev_num,1);
    return ret;

free_cdev:
    cdev_del(&cdev);
    goto free_dev_num;
}

/*Module exit function*/
static void __exit ktimer_exit(void)
{
    pr_info("ktimer module unloaded\n");
}

module_init(ktimer_init);
module_exit(ktimer_exit);

