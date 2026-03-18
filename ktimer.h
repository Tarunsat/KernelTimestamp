/* ktimer.h */
#ifndef KTIMER_H
#define KTIMER_H

#include <linux/ktime.h> // defines ktime_t specifically (the timestamp type)		 
#include <linux/types.h> // gives you u8, u16, ktime_t etc. (kernel type aliases)
 
#define MODBUS_MAX_FRAME 256
#define KIFO_SIZE 1024

struct ktimer_record
{
	ktime_t timestamp_ns; // timestamp of the packet
	u8 data[MODBUS_MAX_FRAME]; // modbus packet
	u16 len; // length of the packet
	
};

/*Made to register the ldisc*/
int ktimer_timestamp_init(void);

/*Made to unregister the ldisc*/
void ktimer_timestamp_exit(void);


#endif

