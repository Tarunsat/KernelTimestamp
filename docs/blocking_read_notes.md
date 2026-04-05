# Blocking read() with Wait Queues

To avoid CPU-intensive polling in userspace, the `ktimer` module implements a blocking `read()` mechanism using Linux **Wait Queues**.

## Why Blocking?

- **Efficiency**: Instead of userspace calling `read()` in a tight loop (polling), which wastes CPU cycles, the process is put to **sleep** until data is ready.
- **Responsiveness**: The process is woken up the instant a Modbus frame is finalized by the timer.
- **Simplicity**: Userspace logic becomes much simpler — just a standard `read()` call that returns when data is available.

## Implementation Details

### 1. Wait Queue Header
A `wait_queue_head_t` is added to the `modbus_ts_ldisc_data` structure in [modbus_ts.h](../modbus_ts.h).
```c
struct modbus_ts_ldisc_data {
    ...
    wait_queue_head_t read_wq;
    ...
};
```
It is initialized in `ldisc_open` using `init_waitqueue_head(&priv->read_wq)`.

### 2. Blocking in `read()`
In `modbus_ts_read` in [user_iface.c](../user_iface.c), if the `kfifo` is empty, the process sleeps:
```c
if (kfifo_is_empty(&g_priv->data_kfifo)) {
    if (file->f_flags & O_NONBLOCK)
        return -EAGAIN;
    if (wait_event_interruptible(g_priv->read_wq, !kfifo_is_empty(&g_priv->data_kfifo)))
        return -ERESTARTSYS;
}
```
- **`wait_event_interruptible`**: Puts the process in `TASK_INTERRUPTIBLE` state. It will only wake up if the condition (`!kfifo_is_empty`) becomes true OR a signal is received.
- **`-ERESTARTSYS`**: Returned if the process is woken by a signal (e.g., Ctrl+C). This allows the kernel to restart the system call or return to userspace as appropriate.

### 3. Waking Up in Timer Callback
In the `interval_timer_callback` in [timestamp.c](../timestamp.c), after pushing a completed frame to the `kfifo`, we wake up any sleeping readers:
```c
kfifo_in(&priv->data_kfifo, &priv->current_frame, 1);
...
wake_up_interruptible(&priv->read_wq);
```
- **`wake_up_interruptible`**: Wakes up all processes waiting on the `read_wq` that are in the `TASK_INTERRUPTIBLE` state.

## Summary of the Flow

1. **Userspace** calls `read()`.
2. **Kernel** checks `kfifo`. If empty, it adds the current process to `read_wq` and schedules it out (sleep).
3. **Hardware** receives data.
4. **Timer** fires, finalizing the frame and pushing it to `kfifo`.
5. **Timer Callback** calls `wake_up_interruptible()`.
6. **Userspace** process is moved back to the run queue, finds data in the `kfifo`, and the `read()` call completes.
