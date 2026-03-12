#include <linux/module.h>   /* THIS_MODULE                          */
#include <linux/tty.h>      /* tty_struct, tty_ldisc_ops, N_DEVELOPMENT */
#include <linux/kernel.h>   /* pr_info, pr_err                      */
#include "ktimer.h"         /* our shared header                    */
#include <linux/slab.h>     /* kmalloc, kfree                       */

static struct tty_ldisc_ops ktimer_ldisc_ops = {
    .owner       = THIS_MODULE,
    .num         = N_DEVELOPMENT,   /* ldisc ID number = 29 */
    .name        = "ktimer",
    .open        = NULL,            /* fill in later */
    .close       = NULL,            /* fill in later */
    .receive_buf = NULL,            /* fill in later */
};

/*Structure to store data for each tty*/
struct ktimer_ldisc_data
{
    struct ktimer_record current_frame;
    bool frame_in_progress;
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

static int ktimer_ldisc_open(struct tty_struct *tty)
{
    struct ktimer_ldisc_data *priv;
    priv = kzalloc(sizeof(*priv),GFP_KERNEL); /*We are deferencing the pointer here(hence allocating memory properly)*/
    if(!priv)
    {
        pr_err("Failed to allocate memory for ldisc data");
        return -ENOMEM;
    }

    priv->frame_in_progress = false; /*Initializing the frame_in_progress flag*/
    tty->disc_data = priv; /* Storing the pointer to the private data in the tty structure*/

    pr_info("ktimer ldisc opened");
    return 0;
}


static void ktimer_ldisc_close(struct tty_struct *tty) {
    struct ktimer_ldisc_data *priv = tty->disc_data;
    kfree(priv);
}


