#include <linux/module.h>   /* THIS_MODULE                          */
#include <linux/tty.h>      /* tty_struct, tty_ldisc_ops, N_DEVELOPMENT */
#include <linux/kernel.h>   /* pr_info, pr_err                      */
#include "ktimer.h"         /* our shared header                    */
#include <linux/slab.h>     /* kmalloc, kfree                       */

/*Open function for ldisc*/
static int ktimer_ldisc_open(struct tty_struct *tty);
/*Close function for ldisc*/
static void ktimer_ldisc_close(struct tty_struct *tty);
/*Receive buffer function for ldisc*/
static void ktimer_ldisc_receive_buf(struct tty_struct *tty, const unsigned char *cp, const char *fp, int count);

static struct tty_ldisc_ops ktimer_ldisc_ops = {
    .owner       = THIS_MODULE,
    .num         = N_DEVELOPMENT,   /* ldisc ID number = 29 */
    .name        = "ktimer",
    .open        = ktimer_ldisc_open,           
    .close       = ktimer_ldisc_close,            
    .receive_buf = ktimer_ldisc_receive_buf,            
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

static void ktimer_ldisc_receive_buf(struct tty_struct *tty, const unsigned char *cp, const char *fp, int count) {
    struct ktimer_ldisc_data *priv = tty->disc_data;
    if (!priv) return;

    // Is this a new frame?
    if (!priv->frame_in_progress) {
        // CAPTURE TIMESTAMP HERE!
        priv->current_frame.timestamp_ns = ktime_get_real();
        priv->frame_in_progress = true;
        priv->current_frame.len = 0;
    }

    /*Checking if the frame is complete (preventing overflow)*/
    int space_available = MODBUS_MAX_FRAME - priv->current_frame.len;
    if(count >space_available)
    {
        count = space_available;
    }
    /*Copying the data to the current frame*/
    unsigned char *current_data_ptr_loc = priv->current_frame.data + priv->current_frame.len;
    memcpy(current_data_ptr_loc,cp,count);

    /*Updating the current used part of the frame*/
    priv->current_frame.len += count;
}

