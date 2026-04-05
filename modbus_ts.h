/* modbus_ts.h */
#ifndef MODBUS_TS_H
#define MODBUS_TS_H

#include <linux/ktime.h> // defines ktime_t specifically (the timestamp type)		 
#include <linux/types.h> // gives you u8, u16, ktime_t etc. (kernel type aliases)
#include <linux/kfifo.h>    /* kfifo_alloc, kfifo_put, kfifo_get    */
#include <linux/hrtimer.h>  /* HRT timer                       */
#include <linux/spinlock.h> /* spinlock_t, spin_lock, spin_unlock */
#include <linux/wait.h>     /* wait_queue_head_t, wait_event_interruptible */
#define MODBUS_MAX_FRAME 256
#define KFIFO_SIZE 1024

/*Structure to store data for each packet*/
struct modbus_ts_record
{
	ktime_t timestamp_ns; // timestamp of the packet
	u8 data[MODBUS_MAX_FRAME]; // modbus packet
	u16 len; // length of the packet
	
};

/*Structure to store data for each ldisc instance*/
struct modbus_ts_ldisc_data
{
    struct modbus_ts_record current_frame;
    bool frame_in_progress;
    struct hrtimer interval_timer;
    unsigned int baudrate;
    spinlock_t lock;
    wait_queue_head_t read_wq;  /* userspace readers sleep here */
    DECLARE_KFIFO(data_kfifo, struct modbus_ts_record, KFIFO_SIZE);
};

/*Made to register the ldisc*/
int modbus_ts_timestamp_init(void);

/*Made to unregister the ldisc*/
void modbus_ts_timestamp_exit(void);

extern struct modbus_ts_ldisc_data *g_priv;


#endif

