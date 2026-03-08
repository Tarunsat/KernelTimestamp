// user_iface.c
#include <linux/module.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Tarun");
MODULE_DESCRIPTION("ktimer module");

/*Module init function*/
static int __init ktimer_init(void)
{
    pr_info("ktimer module loaded\n");
    return 0;
}

/*Module exit function*/
static void __exit ktimer_exit(void)
{
    pr_info("ktimer module unloaded\n");
}

module_init(ktimer_init);
module_exit(ktimer_exit);