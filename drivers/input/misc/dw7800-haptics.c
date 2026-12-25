// SPDX-License-Identifier: GPL-2.0-only
/*
 * Dongwoon DW7800 haptic driver
 *
 * The DW7800 plays signed 8-bit samples written into a FIFO at 8 kHz and
 * drops to standby by itself once the FIFO runs dry.  Rumble effects are
 * played as a sine at the actuator's resonance, streamed in 5 ms packets.
 *
 * Register use and settings follow LG's V30 kernel, which drives the chip
 * through Immersion's TouchSense driver (drivers/tspdrv/ImmVibeSPI.c):
 * 10 ms FIFO timeout, 8 kHz, 2.8 V LDO, and the packet-size readback to
 * resend what the FIFO did not take.  The ~145 Hz resonance is read off
 * LG's own drive waveform in the same file.
 */

#include <linux/atomic.h>
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/kfifo.h>
#include <linux/ktime.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/spinlock.h>
#include <linux/uaccess.h>
#include <linux/wait.h>
#include <linux/workqueue.h>

#define DW7800_INFO			0x00
#define DW7800_DATA			0x04
#define DW7800_SWRESET			0x05
#define DW7800_SWRESET_CMD		0x01
#define DW7800_TIMING			0x06
#define DW7800_TIMING_10MS_8KHZ		0x20
#define DW7800_LDO			0x07
#define DW7800_LDO_2V8			0x08
#define DW7800_HWRESET			0x08
#define DW7800_HWRESET_ENABLE		0x00
#define DW7800_PKTSIZE			0x09

#define DW7800_SAMPLE_RATE		8000
#define DW7800_PACKET			40	/* 5 ms at 8 kHz */
#define DW7800_RESONANCE_HZ		145
#define DW7800_RESENDS			3
#define DW7800_PCM_FIFO_SIZE		1024	/* 128 ms at 8 kHz */

struct dw7800 {
	struct i2c_client *client;
	struct input_dev *input;
	struct miscdevice miscdev;
	struct workqueue_struct *wq;
	struct work_struct work;
	unsigned int magnitude;		/* 0..0xffff, 0 = stop */
	unsigned int phase;
	DECLARE_KFIFO(pcm_fifo, s8, DW7800_PCM_FIFO_SIZE);
	spinlock_t pcm_lock;
	wait_queue_head_t pcm_wq;
	atomic_t pcm_open;
	bool external_control;
	bool suspended;
};

/* Quarter-wave sine, 0..127, 16 steps */
static const u8 dw7800_quarter_sine[] = {
	0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 127,
};

static s8 dw7800_sine(unsigned int phase)
{
	/* phase in 1/64ths of a period */
	unsigned int q = (phase / 16) & 3, i = phase & 15;
	int v;

	switch (q) {
	case 0:
		v = dw7800_quarter_sine[i];
		break;
	case 1:
		v = dw7800_quarter_sine[15 - i];
		break;
	case 2:
		v = -dw7800_quarter_sine[i];
		break;
	default:
		v = -dw7800_quarter_sine[15 - i];
		break;
	}

	return v;
}

static int dw7800_write(struct dw7800 *dw, u8 reg, u8 val)
{
	return i2c_smbus_write_byte_data(dw->client, reg, val);
}

/* Push one packet, resending whatever the FIFO did not accept */
static int dw7800_send_packet(struct dw7800 *dw, const s8 *samples, int len)
{
	u8 buf[DW7800_PACKET + 1];
	int done = 0, tries = DW7800_RESENDS, ret;

	while (done < len && tries--) {
		buf[0] = DW7800_DATA;
		memcpy(buf + 1, samples + done, len - done);
		ret = i2c_master_send(dw->client, buf, len - done + 1);
		if (ret < 0)
			return ret;

		ret = i2c_smbus_read_byte_data(dw->client, DW7800_PKTSIZE);
		if (ret < 0)
			return ret;

		done += ret;
		if (done < len)
			usleep_range(50 * (done + 1), 50 * (done + 1) + 100);
	}

	return done < len ? -EIO : 0;
}

static void dw7800_pcm_reset_fifo(struct dw7800 *dw)
{
	unsigned long flags;

	spin_lock_irqsave(&dw->pcm_lock, flags);
	kfifo_reset(&dw->pcm_fifo);
	spin_unlock_irqrestore(&dw->pcm_lock, flags);
	wake_up_interruptible(&dw->pcm_wq);
}

static void dw7800_work(struct work_struct *work)
{
	struct dw7800 *dw = container_of(work, struct dw7800, work);
	/* phase advance per sample, in 1/64ths of a period, times 1000 */
	const unsigned int step = 64 * 1000 * DW7800_RESONANCE_HZ /
				  DW7800_SAMPLE_RATE;
	s8 samples[DW7800_PACKET];
	unsigned int mag, i;
	ktime_t next = ktime_get();

	dw->phase = 0;
	for (;;) {
		unsigned long flags;
		unsigned int got = 0;
		bool is_pcm = false;
		s64 sleep_us;

		mag = READ_ONCE(dw->magnitude);
		if (mag) {
			/* FF_RUMBLE takes priority over audio-coupled PCM;
			 * drop any stale PCM samples so they do not replay
			 * after the rumble effect ends.
			 */
			if (!kfifo_is_empty(&dw->pcm_fifo))
				dw7800_pcm_reset_fifo(dw);

			for (i = 0; i < DW7800_PACKET; i++) {
				samples[i] = dw7800_sine(dw->phase / 1000) *
					     (int)mag / 0xffff;
				dw->phase = (dw->phase + step) % (64 * 1000);
			}
		} else {
			spin_lock_irqsave(&dw->pcm_lock, flags);
			if (!dw->suspended && dw->external_control)
				got = kfifo_out(&dw->pcm_fifo, samples,
						DW7800_PACKET);
			spin_unlock_irqrestore(&dw->pcm_lock, flags);

			if (!got)
				break;

			if (got < DW7800_PACKET)
				memset(samples + got, 0, DW7800_PACKET - got);
			wake_up_interruptible(&dw->pcm_wq);
			dw->phase = 0;
			is_pcm = true;
		}

		if (dw7800_send_packet(dw, samples, DW7800_PACKET)) {
			dev_err_ratelimited(&dw->client->dev,
					    "failed to feed the FIFO\n");
			if (is_pcm)
				dw7800_pcm_reset_fifo(dw);
			break;
		}

		next = ktime_add_us(next, 5000);
		sleep_us = ktime_us_delta(next, ktime_get());
		if (sleep_us > 200)
			usleep_range(max_t(s64, sleep_us - 300, 100), sleep_us);
		else if (sleep_us < -5000)
			next = ktime_get();
	}
}

static int dw7800_pcm_open(struct inode *inode, struct file *file)
{
	struct dw7800 *dw = container_of(file->private_data, struct dw7800,
					 miscdev);

	if (atomic_cmpxchg(&dw->pcm_open, 0, 1) != 0)
		return -EBUSY;

	dw7800_pcm_reset_fifo(dw);
	file->private_data = dw;
	return 0;
}

static int dw7800_pcm_release(struct inode *inode, struct file *file)
{
	struct dw7800 *dw = file->private_data;

	dw7800_pcm_reset_fifo(dw);
	atomic_set(&dw->pcm_open, 0);
	wake_up_interruptible(&dw->pcm_wq);
	return 0;
}

static ssize_t dw7800_pcm_write(struct file *file, const char __user *buf,
				size_t count, loff_t *ppos)
{
	struct dw7800 *dw = file->private_data;
	s8 tmp[256];
	size_t written = 0;

	if (!count)
		return 0;

	while (written < count) {
		size_t chunk = min_t(size_t, count - written, sizeof(tmp));
		unsigned long flags;
		bool need_work = false;

		if (copy_from_user(tmp, buf + written, chunk))
			return written ? written : -EFAULT;

		spin_lock_irqsave(&dw->pcm_lock, flags);
		if (dw->suspended) {
			spin_unlock_irqrestore(&dw->pcm_lock, flags);
			return written ? written : -EAGAIN;
		}

		if (READ_ONCE(dw->magnitude) || !dw->external_control) {
			/* Rumble active or external control disabled: discard PCM */
			spin_unlock_irqrestore(&dw->pcm_lock, flags);
			written += chunk;
			continue;
		}

		if (kfifo_avail(&dw->pcm_fifo) < chunk &&
		    !(file->f_flags & O_NONBLOCK)) {
			long rem;

			spin_unlock_irqrestore(&dw->pcm_lock, flags);
			rem = wait_event_interruptible_timeout(
				dw->pcm_wq,
				kfifo_avail(&dw->pcm_fifo) >= chunk ||
				dw->suspended ||
				!dw->external_control ||
				READ_ONCE(dw->magnitude) != 0,
				msecs_to_jiffies(50));
			if (rem < 0)
				return written ? written : rem;
			spin_lock_irqsave(&dw->pcm_lock, flags);
			if (dw->suspended) {
				spin_unlock_irqrestore(&dw->pcm_lock, flags);
				return written ? written : -EAGAIN;
			}
			if (READ_ONCE(dw->magnitude) || !dw->external_control) {
				spin_unlock_irqrestore(&dw->pcm_lock, flags);
				written += chunk;
				continue;
			}
		}

		/* Keep latency bounded: drop oldest samples on overflow */
		while (kfifo_avail(&dw->pcm_fifo) < chunk)
			kfifo_skip(&dw->pcm_fifo);

		kfifo_in(&dw->pcm_fifo, tmp, chunk);
		need_work = true;
		spin_unlock_irqrestore(&dw->pcm_lock, flags);

		if (need_work)
			queue_work(dw->wq, &dw->work);

		written += chunk;
	}

	return written;
}

static const struct file_operations dw7800_pcm_fops = {
	.owner		= THIS_MODULE,
	.open		= dw7800_pcm_open,
	.release	= dw7800_pcm_release,
	.write		= dw7800_pcm_write,
	.llseek		= noop_llseek,
};

static ssize_t external_control_show(struct device *dev,
				     struct device_attribute *attr, char *buf)
{
	struct dw7800 *dw = dev_get_drvdata(dev->parent);
	unsigned long flags;
	bool enabled;

	spin_lock_irqsave(&dw->pcm_lock, flags);
	enabled = dw->external_control;
	spin_unlock_irqrestore(&dw->pcm_lock, flags);

	return sysfs_emit(buf, "%d\n", enabled ? 1 : 0);
}

static ssize_t external_control_store(struct device *dev,
				      struct device_attribute *attr,
				      const char *buf, size_t count)
{
	struct dw7800 *dw = dev_get_drvdata(dev->parent);
	unsigned long flags;
	bool enable;
	int ret;

	ret = kstrtobool(buf, &enable);
	if (ret)
		return ret;

	spin_lock_irqsave(&dw->pcm_lock, flags);
	dw->external_control = enable;
	kfifo_reset(&dw->pcm_fifo);
	spin_unlock_irqrestore(&dw->pcm_lock, flags);
	wake_up_interruptible(&dw->pcm_wq);

	return count;
}

static DEVICE_ATTR_RW(external_control);

static struct attribute *dw7800_misc_attrs[] = {
	&dev_attr_external_control.attr,
	NULL,
};
ATTRIBUTE_GROUPS(dw7800_misc);

static int dw7800_play(struct input_dev *input, void *data,
		       struct ff_effect *effect)
{
	struct dw7800 *dw = input_get_drvdata(input);
	unsigned int mag = max(effect->u.rumble.strong_magnitude,
			       effect->u.rumble.weak_magnitude);

	WRITE_ONCE(dw->magnitude, mag);
	if (mag)
		queue_work(dw->wq, &dw->work);

	return 0;
}

static int dw7800_power_on(struct dw7800 *dw)
{
	int ret;

	ret = dw7800_write(dw, DW7800_SWRESET, DW7800_SWRESET_CMD);
	if (ret)
		return ret;
	usleep_range(1000, 2000);

	ret = dw7800_write(dw, DW7800_TIMING, DW7800_TIMING_10MS_8KHZ);
	if (!ret)
		ret = dw7800_write(dw, DW7800_LDO, DW7800_LDO_2V8);
	if (!ret)
		ret = dw7800_write(dw, DW7800_HWRESET, DW7800_HWRESET_ENABLE);

	return ret;
}

static void dw7800_close(struct input_dev *input)
{
	struct dw7800 *dw = input_get_drvdata(input);

	WRITE_ONCE(dw->magnitude, 0);
	cancel_work_sync(&dw->work);
}

static void dw7800_destroy_wq(void *data)
{
	destroy_workqueue(data);
}

static int dw7800_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct dw7800 *dw;
	int ret;

	dw = devm_kzalloc(dev, sizeof(*dw), GFP_KERNEL);
	if (!dw)
		return -ENOMEM;

	dw->client = client;
	dw->wq = alloc_workqueue("dw7800-haptics", WQ_UNBOUND | WQ_HIGHPRI, 1);
	if (!dw->wq)
		return -ENOMEM;

	ret = devm_add_action_or_reset(dev, dw7800_destroy_wq, dw->wq);
	if (ret)
		return ret;

	INIT_KFIFO(dw->pcm_fifo);
	spin_lock_init(&dw->pcm_lock);
	init_waitqueue_head(&dw->pcm_wq);
	atomic_set(&dw->pcm_open, 0);

	INIT_WORK(&dw->work, dw7800_work);
	i2c_set_clientdata(client, dw);

	ret = i2c_smbus_read_byte_data(client, DW7800_INFO);
	if (ret < 0)
		return dev_err_probe(dev, ret, "failed to probe DW7800\n");

	ret = dw7800_power_on(dw);
	if (ret)
		return dev_err_probe(dev, ret, "failed to probe DW7800\n");

	dw->input = devm_input_allocate_device(dev);
	if (!dw->input)
		return -ENOMEM;

	dw->input->name = "dw7800-haptics";
	dw->input->id.bustype = BUS_I2C;
	dw->input->close = dw7800_close;
	input_set_drvdata(dw->input, dw);
	input_set_capability(dw->input, EV_FF, FF_RUMBLE);

	ret = input_ff_create_memless(dw->input, NULL, dw7800_play);
	if (ret)
		return dev_err_probe(dev, ret, "failed to create FF device\n");

	ret = input_register_device(dw->input);
	if (ret)
		return ret;

	dw->miscdev.minor = MISC_DYNAMIC_MINOR;
	dw->miscdev.name = "dw7800_haptics";
	dw->miscdev.fops = &dw7800_pcm_fops;
	dw->miscdev.parent = dev;
	dw->miscdev.groups = dw7800_misc_groups;

	ret = misc_register(&dw->miscdev);
	if (ret)
		return dev_err_probe(dev, ret, "failed to register misc device\n");

	return 0;
}

static void dw7800_remove(struct i2c_client *client)
{
	struct dw7800 *dw = i2c_get_clientdata(client);

	misc_deregister(&dw->miscdev);
	dw7800_pcm_reset_fifo(dw);
	WRITE_ONCE(dw->magnitude, 0);
	cancel_work_sync(&dw->work);
}

static int dw7800_suspend(struct device *dev)
{
	struct dw7800 *dw = dev_get_drvdata(dev);
	unsigned long flags;

	spin_lock_irqsave(&dw->pcm_lock, flags);
	dw->suspended = true;
	dw->external_control = false;
	kfifo_reset(&dw->pcm_fifo);
	spin_unlock_irqrestore(&dw->pcm_lock, flags);
	wake_up_interruptible(&dw->pcm_wq);

	WRITE_ONCE(dw->magnitude, 0);
	cancel_work_sync(&dw->work);

	return 0;
}

static int dw7800_resume(struct device *dev)
{
	struct dw7800 *dw = dev_get_drvdata(dev);
	unsigned long flags;
	int ret;

	ret = dw7800_power_on(dw);
	if (ret)
		return ret;

	spin_lock_irqsave(&dw->pcm_lock, flags);
	dw->suspended = false;
	spin_unlock_irqrestore(&dw->pcm_lock, flags);

	return 0;
}

static DEFINE_SIMPLE_DEV_PM_OPS(dw7800_pm_ops, dw7800_suspend, dw7800_resume);

static const struct of_device_id dw7800_of_match[] = {
	{ .compatible = "dongwoon,dw7800" },
	{ }
};
MODULE_DEVICE_TABLE(of, dw7800_of_match);

static struct i2c_driver dw7800_driver = {
	.driver = {
		.name = "dw7800-haptics",
		.of_match_table = dw7800_of_match,
		.pm = pm_sleep_ptr(&dw7800_pm_ops),
	},
	.probe = dw7800_probe,
	.remove = dw7800_remove,
};
module_i2c_driver(dw7800_driver);

MODULE_DESCRIPTION("Dongwoon DW7800 haptic driver");
MODULE_LICENSE("GPL");
