# Spinlock Implementation in ktimer

The `ktimer` module uses a spinlock to protect shared data (`current_frame` and `frame_in_progress`) from race conditions between the TTY line discipline's `receive_buf` callback and the high-resolution timer (`hrtimer`) callback.

## Why a Spinlock?

- **`receive_buf`**: Runs in **softirq context** (bottom half). It collects incoming bytes and stores them in `current_frame`.
- **`interval_timer_callback`**: Runs in **hardirq context** (interrupt context). It finalizes the `current_frame` and moves it to the `kfifo`.

Because these two can execute concurrently (on different CPUs) or the timer can preempt the `receive_buf` (on the same CPU), we need a locking mechanism. A **spinlock** is used because it is safe to use in interrupt contexts where sleeping is not allowed.

## Implementation Details

### 1. Structure Definition
The lock is defined as part of the `modbus_ts_ldisc_data` structure in [modbus_ts.h](../modbus_ts.h).
```c
struct modbus_ts_ldisc_data {
    ...
    spinlock_t lock;
    ...
};
```

### 2. Initialization
The lock is initialized in `modbus_ts_ldisc_open` in [timestamp.c](../timestamp.c) using `spin_lock_init`.
```c
spin_lock_init(&priv->lock);
```

### 3. Usage in `receive_buf` (Softirq)
In `receive_buf`, we use `spin_lock_irqsave` to:
1. Save the current CPU interrupt flags into a variable (`flags`).
2. Disable local interrupts on the CPU.
3. Acquire the spinlock.

This prevents the timer (hardirq) from preempting the `receive_buf` (softirq) on the same CPU while the lock is held.

```c
unsigned long flags;
struct modbus_ts_ldisc_data *priv = tty->disc_data;

spin_lock_irqsave(&priv->lock, flags);
// Access current_frame, frame_in_progress
spin_unlock_irqrestore(&priv->lock, flags);
```

### 4. Usage in `interval_timer_callback` (Hardirq)
Since the timer callback already runs in an interrupt context (where interrupts are typically already disabled), we only need to use `spin_lock` to protect against concurrent access from other CPUs in a symmetric multiprocessing (SMP) system.

```c
spin_lock(&priv->lock);
// Move frame to kfifo, reset frame_in_progress
spin_unlock(&priv->lock);
```

## The `flags` Variable
The `unsigned long flags` variable in `spin_lock_irqsave` is used to store the snapshot of the CPU's interrupt state *before* the lock was taken.
- `spin_lock_irqsave` writes to it.
- `spin_unlock_irqrestore` reads from it to restore the CPU to its previous state (whether interrupts were enabled or disabled).
