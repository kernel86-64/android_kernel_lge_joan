// SPDX-License-Identifier: GPL-2.0-only
/* IDTP9223 receiver on LG joan. Register layout follows LG's GPL driver. */
#include <linux/alarmtimer.h>
#include <linux/atomic.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/notifier.h>
#include <linux/of.h>
#include <linux/pm_wakeup.h>
#include <linux/power_supply.h>
#include <linux/workqueue.h>

struct idt_rx {
	struct i2c_client *client;
	struct power_supply *battery, *charger, *psy;
	struct gpio_desc *disable, *interrupt;
	struct notifier_block nb;
	struct delayed_work work;
	struct alarm alarm;
	struct mutex lock;
	int irq, health, charge_status;
	unsigned int probe_polls;
	bool online, blocked, thermal_paused, pad_irq_seen, stopping;
};
/* Can only lower LG's 45 C cutoff; useful for testing without heating a cell. */
static unsigned int max_temp = 450;
static int set_max_temp(const char *s, const struct kernel_param *kp)
{
	unsigned int n;
	int ret = kstrtouint(s, 0, &n);

	if (ret)
		return ret;
	if (n < 300 || n > 450)
		return -EINVAL;
	return param_set_uint(s, kp);
}
static const struct kernel_param_ops temp_ops = {
	.set = set_max_temp,
	.get = param_get_uint,
};
module_param_cb(max_temp, &temp_ops, &max_temp, 0644);
MODULE_PARM_DESC(max_temp, "Battery cutoff in deci-C, 300..450 (default 450)");

static int idt_read(struct idt_rx *rx, u16 reg, u8 *value)
{
	u8 addr[] = { reg >> 8, reg & 255 };
	struct i2c_msg msg[] = {
		{ .addr = rx->client->addr, .len = 2, .buf = addr },
		{ .addr = rx->client->addr,
		  .flags = I2C_M_RD,
		  .len = 1,
		  .buf = value },
	};
	int ret = i2c_transfer(rx->client->adapter, msg, ARRAY_SIZE(msg));
	return ret == ARRAY_SIZE(msg) ? 0 : ret < 0 ? ret : -EIO;
}

static void idt_alarm(struct alarm *alarm, ktime_t now)
{
	struct idt_rx *rx = container_of(alarm, struct idt_rx, alarm);

	pm_wakeup_event(&rx->client->dev, 3000);
	mod_delayed_work(system_percpu_wq, &rx->work, 0);
}

static void idt_work(struct work_struct *work)
{
	struct idt_rx *rx =
		container_of(to_delayed_work(work), struct idt_rx, work);
	union power_supply_propval temp, status;
	bool online = false, blocked, thermal_paused, pad_irq, changed;
	int health, ret;
	u8 fw, mode;

	mutex_lock(&rx->lock);
	if (rx->stopping)
		goto out;
	pad_irq = xchg(&rx->pad_irq_seen, false);
	ret = power_supply_get_property(rx->battery, POWER_SUPPLY_PROP_TEMP,
					&temp);
	blocked = rx->blocked;
	health = POWER_SUPPLY_HEALTH_GOOD;
	if (ret) {
		blocked = true;
		health = POWER_SUPPLY_HEALTH_UNKNOWN;
	} else if (temp.intval >= READ_ONCE(max_temp)) {
		blocked = true;
		health = POWER_SUPPLY_HEALTH_OVERHEAT;
	} else if (temp.intval <= 0) {
		blocked = true;
		health = POWER_SUPPLY_HEALTH_COLD;
	} else if (temp.intval >= 30 &&
		   temp.intval <= READ_ONCE(max_temp) - 30) {
		blocked = false;
	} else if (blocked) {
		health = rx->health;
	}
	thermal_paused = blocked && (rx->online || rx->thermal_paused || pad_irq);
	gpiod_set_value_cansleep(rx->disable, blocked);
	/* The receiver is intentionally unpowered (NACKs) away from a pad. */
	if (!blocked && !idt_read(rx, 0x06, &fw) &&
	    !idt_read(rx, fw >= 0x09 ? 0x4c : 0x4d, &mode))
		online = !!(mode & (fw >= 0x09 ? (BIT(5) | BIT(6)) :
						 (BIT(0) | BIT(1))));
	if (online) {
		if (power_supply_get_property(rx->charger,
					      POWER_SUPPLY_PROP_STATUS, &status))
			status.intval = POWER_SUPPLY_STATUS_UNKNOWN;
	} else {
		status.intval = thermal_paused ?
			POWER_SUPPLY_STATUS_NOT_CHARGING :
			POWER_SUPPLY_STATUS_DISCHARGING;
	}
	changed = online != rx->online || health != rx->health ||
		  blocked != rx->blocked || status.intval != rx->charge_status;
	rx->charge_status = status.intval;
	if (changed)
		dev_info(&rx->client->dev,
			 "online=%d inhibited=%d temp=%d health=%d\n", online,
			 blocked, ret ? -999 : temp.intval, health);
	rx->online = online;
	rx->blocked = blocked;
	rx->thermal_paused = thermal_paused;
	rx->health = health;
	/* Poll and wake ONLY while actively wireless-charging or recovering from a pad thermal pause. */
	if (online || thermal_paused) {
		alarm_start_timer(&rx->alarm,
				  ms_to_ktime(online ? 5000 : 30000), true);
		schedule_delayed_work(&rx->work, msecs_to_jiffies(2000));
	} else {
		alarm_try_to_cancel(&rx->alarm);
		if (rx->probe_polls > 0) {
			rx->probe_polls--;
			schedule_delayed_work(&rx->work, msecs_to_jiffies(1000));
		}
	}
	mutex_unlock(&rx->lock);
	if (changed)
		power_supply_changed(rx->psy);
	return;
out:
	mutex_unlock(&rx->lock);
}

static irqreturn_t idt_irq(int irq, void *data)
{
	struct idt_rx *rx = data;

	pm_wakeup_event(&rx->client->dev, 3000);
	WRITE_ONCE(rx->pad_irq_seen, true);
	WRITE_ONCE(rx->probe_polls, 3);
	mod_delayed_work(system_percpu_wq, &rx->work, 0);
	return IRQ_HANDLED;
}

static int idt_psy_notifier(struct notifier_block *nb, unsigned long event,
			    void *data)
{
	struct idt_rx *rx = container_of(nb, struct idt_rx, nb);
	struct power_supply *psy = data;

	if (event == PSY_EVENT_PROP_CHANGED &&
	    (psy == rx->charger || psy == rx->battery)) {
		WRITE_ONCE(rx->probe_polls, 3);
		mod_delayed_work(system_percpu_wq, &rx->work, 0);
	}
	return NOTIFY_OK;
}

static enum power_supply_property idt_properties[] = {
	POWER_SUPPLY_PROP_ONLINE,
	POWER_SUPPLY_PROP_HEALTH,
	POWER_SUPPLY_PROP_STATUS,
};
static int idt_get_property(struct power_supply *psy,
			    enum power_supply_property prop,
			    union power_supply_propval *val)
{
	struct idt_rx *rx = power_supply_get_drvdata(psy);
	int ret = 0;

	mutex_lock(&rx->lock);
	switch (prop) {
	case POWER_SUPPLY_PROP_ONLINE:
		val->intval = rx->online;
		break;
	case POWER_SUPPLY_PROP_STATUS:
		val->intval = rx->charge_status;
		break;
	case POWER_SUPPLY_PROP_HEALTH:
		val->intval = rx->health;
		break;
	default:
		ret = -EINVAL;
	}
	mutex_unlock(&rx->lock);
	return ret;
}
static const struct power_supply_desc idt_desc = {
	.name = "idtp9223-wireless",
	.type = POWER_SUPPLY_TYPE_WIRELESS,
	.properties = idt_properties,
	.num_properties = ARRAY_SIZE(idt_properties),
	.get_property = idt_get_property,
};

static void idt_stop(void *data)
{
	struct idt_rx *rx = data;

	power_supply_unreg_notifier(&rx->nb);
	mutex_lock(&rx->lock);
	rx->stopping = true;
	mutex_unlock(&rx->lock);
	if (rx->irq > 0) {
		disable_irq_wake(rx->irq);
		disable_irq(rx->irq);
	}
	alarm_cancel(&rx->alarm);
	cancel_delayed_work_sync(&rx->work);
	/* No temperature monitoring after unbind: leave the receiver inhibited. */
	gpiod_set_value_cansleep(rx->disable, 1);
}

static int idt_probe(struct i2c_client *client)
{
	struct power_supply_config cfg = {};
	struct idt_rx *rx;
	int ret;

	rx = devm_kzalloc(&client->dev, sizeof(*rx), GFP_KERNEL);
	if (!rx)
		return -ENOMEM;
	rx->client = client;
	mutex_init(&rx->lock);
	rx->blocked = false;
	rx->health = POWER_SUPPLY_HEALTH_GOOD;
	rx->charge_status = POWER_SUPPLY_STATUS_DISCHARGING;
	rx->probe_polls = 2;
	rx->disable = devm_gpiod_get(&client->dev, "disable", GPIOD_OUT_HIGH);
	if (IS_ERR(rx->disable))
		return dev_err_probe(&client->dev, PTR_ERR(rx->disable),
				     "disable GPIO\n");
	rx->interrupt = devm_gpiod_get(&client->dev, "interrupt", GPIOD_IN);
	if (IS_ERR(rx->interrupt))
		return dev_err_probe(&client->dev, PTR_ERR(rx->interrupt),
				     "interrupt GPIO\n");

	rx->battery = devm_power_supply_get_by_reference(&client->dev,
							 "power-supplies");
	if (IS_ERR(rx->battery))
		return dev_err_probe(&client->dev, PTR_ERR(rx->battery),
				     "battery supply\n");
	if (!rx->battery)
		return -EPROBE_DEFER;
	rx->charger = devm_power_supply_get_by_reference(&client->dev,
							 "charger-supply");
	if (IS_ERR(rx->charger))
		return dev_err_probe(&client->dev, PTR_ERR(rx->charger),
				     "charger supply\n");
	if (!rx->charger)
		return -EPROBE_DEFER;

	INIT_DELAYED_WORK(&rx->work, idt_work);
	alarm_init(&rx->alarm, ALARM_BOOTTIME, idt_alarm);
	ret = devm_device_init_wakeup(&client->dev);
	if (ret)
		return ret;
	cfg.drv_data = rx;
	cfg.fwnode = dev_fwnode(&client->dev);
	rx->psy = devm_power_supply_register(&client->dev, &idt_desc, &cfg);
	if (IS_ERR(rx->psy))
		return PTR_ERR(rx->psy);
	rx->irq = gpiod_to_irq(rx->interrupt);
	if (rx->irq < 0)
		return rx->irq;
	ret = devm_request_threaded_irq(&client->dev, rx->irq, NULL, idt_irq,
					IRQF_ONESHOT | IRQF_TRIGGER_RISING |
						IRQF_TRIGGER_FALLING,
					"idtp9223", rx);
	if (ret)
		return ret;
	ret = enable_irq_wake(rx->irq);
	if (ret)
		return ret;
	rx->nb.notifier_call = idt_psy_notifier;
	ret = power_supply_reg_notifier(&rx->nb);
	if (ret) {
		disable_irq_wake(rx->irq);
		return ret;
	}
	ret = devm_add_action_or_reset(&client->dev, idt_stop, rx);
	if (ret)
		return ret;
	schedule_delayed_work(&rx->work, 0);
	return 0;
}
static const struct of_device_id idt_of_match[] = { { .compatible =
							      "idt,p9223" },
						    {} };
MODULE_DEVICE_TABLE(of, idt_of_match);
static const struct i2c_device_id idt_ids[] = { { "idtp9223" }, {} };
MODULE_DEVICE_TABLE(i2c, idt_ids);
static struct i2c_driver idt_driver = {
	.driver = { .name = "idtp9223", .of_match_table = idt_of_match },
	.probe = idt_probe,
	.id_table = idt_ids,
};
module_i2c_driver(idt_driver);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("IDTP9223 wireless receiver with battery temperature cutoff");
