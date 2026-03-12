#include <linux/module.h>   /* THIS_MODULE                          */
#include <linux/tty.h>      /* tty_struct, tty_ldisc_ops, N_DEVELOPMENT */
#include <linux/kernel.h>   /* pr_info, pr_err                      */
#include "ktimer.h"         /* our shared header                    */

static struct tty_ldisc_ops ktimer_ldisc_ops = {
    .owner       = THIS_MODULE,
    .num         = N_DEVELOPMENT,   /* ldisc ID number = 29 */
    .name        = "ktimer",
    .open        = NULL,            /* fill in later */
    .close       = NULL,            /* fill in later */
    .receive_buf = NULL,            /* fill in later */
};

/*Made to register the ldisc*/
int ktimer_timestamp_init(void)
{
    int ret = tty_register_ldisc(&ktimer_ldisc_ops);
    if(ret)
    {
        pr_err("Failed to register ldisc");
        return ret;
    }
    pr_info("ktimer ldisc registered");
    return 0;
}

/*Made to unregister the ldisc*/
void ktimer_timestamp_exit(void)
{
    tty_unregister_ldisc(&ktimer_ldisc_ops);
    pr_info("ktimer ldisc unregistered");
}
