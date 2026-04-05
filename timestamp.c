#include <linux/module.h>   /* THIS_MODULE                          */
#include <linux/tty.h>      /* tty_struct, tty_ldisc_ops, N_DEVELOPMENT */
#include <linux/kernel.h>   /* pr_info, pr_err                      */
#include "modbus_ts.h"         /* our shared header                    */
#include <linux/slab.h>     /* kmalloc, kfree                       */
#include <linux/ktime.h>    /* ktime_get_real                       */

/*-------------------------------------------------------------------------------------*/
/*Ldisc function prototypes*/
/*-------------------------------------------------------------------------------------*/
/*Open function for ldisc*/
static int modbus_ts_ldisc_open(struct tty_struct *tty);
/*Close function for ldisc*/
static void modbus_ts_ldisc_close(struct tty_struct *tty);
/*Receive buffer function for ldisc*/
static void modbus_ts_ldisc_receive_buf(struct tty_struct *tty, const u8 *cp, const u8 *fp, size_t count);
/*Callback function for the interval timer*/
static enum hrtimer_restart interval_timer_callback(struct hrtimer *timer);
/*Function to start the interval timer*/
static void start_interval_timer(struct hrtimer *timer,unsigned int baudrate);
/*Function to stop the interval timer*/
void stop_interval_timer(struct hrtimer *timer);
/*Write passthrough — forwards userspace writes to the hardware driver*/
static ssize_t modbus_ts_ldisc_write(struct tty_struct *tty, struct file *file, const unsigned char *buf, size_t nr);
/*Function to initialize the interval timer*/
static void init_interval_timer(struct hrtimer *timer);

/*-------------------------------------------------------------------------------------*/
/*GLobal variable initialization*/
/*-------------------------------------------------------------------------------------*/
struct modbus_ts_ldisc_data *g_priv = NULL;


static struct tty_ldisc_ops modbus_ts_ldisc_ops = {
    .owner       = THIS_MODULE,
    .num         = N_DEVELOPMENT,   /* ldisc ID number = 29 */
    .name        = "Modbus_timestamp",
    .open        = modbus_ts_ldisc_open,
    .close       = modbus_ts_ldisc_close,
    .receive_buf = modbus_ts_ldisc_receive_buf,
    .write       = modbus_ts_ldisc_write, /* passthrough so userspace can still send */
};

/*Made to register the ldisc*/
int modbus_ts_timestamp_init(void)
{
    int ret = tty_register_ldisc(&modbus_ts_ldisc_ops);
    if(ret)
    {
        pr_err("Failed to register ldisc");
        return ret;
    }
    pr_info("Modbus_timestamp ldisc registered");
    return 0;
}

/*Made to unregister the ldisc*/
void modbus_ts_timestamp_exit(void)
{
    tty_unregister_ldisc(&modbus_ts_ldisc_ops);
    pr_info("Modbus_timestamp ldisc unregistered");
}

static int modbus_ts_ldisc_open(struct tty_struct *tty)
{
    struct modbus_ts_ldisc_data *priv;
    priv = kzalloc(sizeof(*priv),GFP_KERNEL); /*We are deferencing the pointer here(hence allocating memory properly)*/
    if(!priv)
    {
        pr_err("Failed to allocate memory for ldisc data");
        return -ENOMEM;
    }
    spin_lock_init(&priv->lock);
    init_waitqueue_head(&priv->read_wq);
    INIT_KFIFO(priv->data_kfifo);

    priv->frame_in_progress = false; /*Initializing the frame_in_progress flag*/
    priv->baudrate = tty_get_baud_rate(tty);

    /*
     * CRITICAL: Set receive_room so the kernel's tty_ldisc_receive_buf()
     * does not clip incoming data to 0 bytes.
     * When receive_buf2 is not defined, the kernel does:
     *   count = min(count, tty->receive_room)
     * If receive_room == 0 (the default), receive_buf() is NEVER called.
     */
    tty->receive_room = 65536;

    tty->disc_data = priv; /* Storing the pointer to the private data in the tty structure*/
    g_priv = priv;
    init_interval_timer(&priv->interval_timer);
    pr_info("Modbus_timestamp ldisc opened");
    return 0;
}


static void modbus_ts_ldisc_close(struct tty_struct *tty) {
    struct modbus_ts_ldisc_data *priv = tty->disc_data;
    stop_interval_timer(&priv->interval_timer);
    g_priv = NULL;
    kfree(priv);
}

static ssize_t modbus_ts_ldisc_write(struct tty_struct *tty, struct file *file,
                                     const unsigned char *buf, size_t nr)
{
    /* We only timestamp incoming data. Outgoing writes pass straight to hardware. */
    if (tty->ops->write)
        return tty->ops->write(tty, buf, nr);
    return -EIO;
}

static void modbus_ts_ldisc_receive_buf(struct tty_struct *tty, const u8 *cp, const u8 *fp, size_t count) {

    unsigned long flags; // stores the snapshot of the CPU flags before disabling interrupts 
    struct modbus_ts_ldisc_data *priv = tty->disc_data;
    if (!priv) return;
    spin_lock_irqsave(&priv->lock,flags);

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

    spin_unlock_irqrestore(&priv->lock,flags); //unlocking and restoring flags to how it was before

    start_interval_timer(&priv->interval_timer,priv->baudrate);
}

static enum hrtimer_restart interval_timer_callback(struct hrtimer *timer)
{
    pr_info("Interval timer exhausted!\n");
    struct modbus_ts_ldisc_data *priv = container_of(timer, struct modbus_ts_ldisc_data, interval_timer);
    spin_lock(&priv->lock);
    kfifo_in(&priv->data_kfifo,&priv->current_frame,1);/*Adding 1 frame at a time to kfifo*/
    priv->frame_in_progress = false;
    spin_unlock(&priv->lock);
    wake_up_interruptible(&priv->read_wq); /* wake any blocked read() */
    return HRTIMER_NORESTART;
}
static void init_interval_timer(struct hrtimer *timer)
{
    hrtimer_init(timer,CLOCK_MONOTONIC,HRTIMER_MODE_REL);
    timer->function = &interval_timer_callback;
}
static void start_interval_timer(struct hrtimer *timer,unsigned int baudrate)
{
    if(!baudrate)
    {
        pr_err("Baudrate is zero, cannot start interval timer\n");
        return;
    }
    /*
     * Modbus RTU inter-frame silence gap:
     * - For baud rates >= 19200: fixed 1.75 ms per spec
     * - For lower baud rates: 3.5 char-times = 3.5 * 11 bits = 38.5 bit-times
     */
    u64 interval_ns;
    if (baudrate >= 19200)
        interval_ns = 1750000ULL;                    /* 1.75 ms fixed */
    else
        interval_ns = 385ULL * 100000000ULL / baudrate; /* 3.5 * 11 bit-times */
    ktime_t interval = ktime_set(0,interval_ns);
    hrtimer_start(timer,interval,HRTIMER_MODE_REL);
}

void stop_interval_timer(struct hrtimer *timer)
{
    hrtimer_cancel(timer);
    pr_info("Interval timer cancelled");
}
