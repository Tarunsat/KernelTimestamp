#include <linux/module.h>   /* THIS_MODULE                          */
#include <linux/tty.h>      /* tty_struct, tty_ldisc_ops, N_DEVELOPMENT */
#include <linux/kernel.h>   /* pr_info, pr_err                      */
#include "modbus_ts.h"         /* our shared header                    */
#include <linux/slab.h>     /* kmalloc, kfree                       */
#include <linux/hrtimer.h>  /* HRT timer                       */
#include <linux/ktime.h>    /* ktime_get_real                       */
#include <linux/kfifo.h>    /* kfifo_alloc, kfifo_put, kfifo_get    */

/*Open function for ldisc*/
static int modbus_ts_ldisc_open(struct tty_struct *tty);
/*Close function for ldisc*/
static void modbus_ts_ldisc_close(struct tty_struct *tty);
/*Receive buffer function for ldisc*/
static void modbus_ts_ldisc_receive_buf(struct tty_struct *tty, const unsigned char *cp, const char *fp, int count);
/*Callback function for the interval timer*/
static enum hrtimer_restart interval_timer_callback(struct hrtimer *timer);
/*Function to start the interval timer*/
static void start_interval_timer(struct hrtimer *timer,unsigned int baudrate);
/*Function to stop the interval timer*/
void stop_interval_timer(struct hrtimer *timer);


static struct tty_ldisc_ops modbus_ts_ldisc_ops = {
    .owner       = THIS_MODULE,
    .num         = N_DEVELOPMENT,   /* ldisc ID number = 29 */
    .name        = "Modbus_timestamp",
    .open        = modbus_ts_ldisc_open,           
    .close       = modbus_ts_ldisc_close,            
    .receive_buf = modbus_ts_ldisc_receive_buf,            
};

/*Structure to store data for each tty*/
struct modbus_ts_ldisc_data
{
    struct modbus_ts_record current_frame;
    bool frame_in_progress;
    struct hrtimer interval_timer;
    unsigned int baudrate;
    struct kfifo data_kfifo;
    struct kfifo data_size_kfifo;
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
    int ret = kfifo_alloc(&priv->data_kfifo,KIFO_SIZE,GFP_KERNEL);
    if(ret)
    {
        pr_err("Failed to allocate memory for kfifo");
        kfree(priv);
        return ret;
    }
    ret = kfifo_alloc(&priv->data_size_kfifo,KIFO_SIZE,GFP_KERNEL);
    if(ret)
    {
        pr_err("Failed to allocate memory for kfifo");
        kfree(priv);
        return ret;
    }

    priv->frame_in_progress = false; /*Initializing the frame_in_progress flag*/
    priv->baudrate = tty_get_baud_rate(tty);
    tty->disc_data = priv; /* Storing the pointer to the private data in the tty structure*/
    init_interval_timer(&priv->interval_timer);
    pr_info("Modbus_timestamp ldisc opened");
    return 0;
}


static void modbus_ts_ldisc_close(struct tty_struct *tty) {
    struct modbus_ts_ldisc_data *priv = tty->disc_data;
    stop_interval_timer(&priv->interval_timer);
    kfree(priv);
}

static void modbus_ts_ldisc_receive_buf(struct tty_struct *tty, const unsigned char *cp, const char *fp, int count) {
    struct modbus_ts_ldisc_data *priv = tty->disc_data;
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

    start_interval_timer(&priv->interval_timer,priv->baudrate);
}

static enum hrtimer_restart interval_timer_callback(struct hrtimer *timer)
{
    pr_info("Interval timer exhausted!\n");
    struct modbus_ts_ldisc_data *priv = container_of(timer, struct modbus_ts_ldisc_data, interval_timer);
    kfifo_in(&priv->data_kfifo,&priv->current_frame,sizeof(struct modbus_ts_record));
    kfifo_in(&priv->data_size_kfifo,&priv->current_frame.len,sizeof(u16));
    priv->frame_in_progress = false;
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
    u64 interval_ns = 35ULL * 1000000000ULL / baudrate;
    ktime_t interval = ktime_set(0,interval_ns);
    hrtimer_start(timer,interval,HRTIMER_MODE_REL);
}

void stop_interval_timer(struct hrtimer *timer)
{
    hrtimer_cancel(timer);
    pr_info("Interval timer cancelled");
}
