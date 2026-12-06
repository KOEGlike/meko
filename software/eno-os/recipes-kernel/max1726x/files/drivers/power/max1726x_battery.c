// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Fuel gauge driver for the Maxim MAX17260 (ModelGauge m5 EZ)
 *
 * Based on the Maxim Integrated / Analog Devices max1726x driver v1.0.3:
 * Copyright (C) 2018 Maxim Integrated
 * Authors: Mahir Ozturk, Jason Cole, Kerem Sahin
 */

#include <linux/bitfield.h>
#include <linux/bits.h>
#include <linux/device.h>
#include <linux/i2c.h>
#include <linux/interrupt.h>
#include <linux/math64.h>
#include <linux/minmax.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/power_supply.h>
#include <linux/property.h>
#include <linux/regmap.h>

#define MAX1726X_STATUS			0x00
#define   MAX1726X_STATUS_POR		BIT(1)	/* Power-on reset, model not loaded */
#define   MAX1726X_STATUS_BST		BIT(3)	/* Battery absent */
/* Alert flags: current, voltage, temperature and SOC min/max */
#define   MAX1726X_STATUS_ALERTS	(BIT(2) | BIT(6) | GENMASK(10, 8) | GENMASK(14, 12))
#define MAX1726X_VALRTTH		0x01
#define   MAX1726X_ALRTTH_MIN		GENMASK(7, 0)
#define   MAX1726X_ALRTTH_MAX		GENMASK(15, 8)
#define MAX1726X_TALRTTH		0x02
#define MAX1726X_REPCAP			0x05
#define MAX1726X_REPSOC			0x06
#define MAX1726X_TEMP			0x08
#define MAX1726X_VCELL			0x09
#define MAX1726X_CURRENT		0x0a
#define MAX1726X_AVGCURRENT		0x0b
#define MAX1726X_FULLCAPREP		0x10
#define MAX1726X_TTE			0x11
#define MAX1726X_DESIGNCAP		0x18
#define MAX1726X_AVGVCELL		0x19
#define MAX1726X_MAXMINVOLT		0x1b
#define MAX1726X_CONFIG			0x1d
#define   MAX1726X_CONFIG_AEN		BIT(2)	/* Enable the ALRT pin */
#define MAX1726X_ICHGTERM		0x1e
#define MAX1726X_TTF			0x20
#define MAX1726X_DEVNAME		0x21
#define MAX1726X_VEMPTY			0x3a
#define   MAX1726X_VEMPTY_VE		GENMASK(15, 7)	/* Empty voltage, 10 mV */
#define MAX1726X_FSTAT			0x3d
#define   MAX1726X_FSTAT_DNR		BIT(0)	/* Data not ready */
#define MAX1726X_QH			0x4d
#define MAX1726X_SOFT_WAKEUP		0x60
#define   MAX1726X_SOFT_WAKEUP_WAKE	0x0090
#define   MAX1726X_SOFT_WAKEUP_CLEAR	0x0000
#define MAX1726X_HIBCFG			0xba
#define MAX1726X_MODELCFG		0xdb
#define   MAX1726X_MODELCFG_REFRESH	BIT(15)
#define   MAX1726X_MODELCFG_VCHG	BIT(10)	/* Charge voltage above 4.275 V */
#define MAX1726X_VFOCV			0xfb

#define MAX1726X_DEFAULT_RSNS_UOHM	10000
/* Above this charge voltage the EZ model for 4.35 V cells is used */
#define MAX1726X_VCHG_THRESHOLD_UV	4275000
/* RepCap within this many LSBs of FullCapRep counts as full */
#define MAX1726X_FULL_THRESHOLD		10
#define MAX1726X_VMAX_TOLERANCE_UV	50000

struct max1726x {
	struct device *dev;
	struct regmap *regmap;
	struct power_supply *battery;
	struct power_supply_battery_info *info;
	u32 rsns_uohm;
};

static const struct regmap_config max1726x_regmap_config = {
	.reg_bits = 8,
	.val_bits = 16,
	.max_register = MAX1726X_VFOCV,
	.val_format_endian = REGMAP_ENDIAN_LITTLE,
	/* Almost every register is a live measurement: no cache */
	.cache_type = REGCACHE_NONE,
};

/* Register value to power supply units, for the sense resistor in use */

static int max1726x_voltage_to_uv(unsigned int reg)
{
	return reg * 625 / 8;			/* 78.125 uV */
}

static int max1726x_capacity_to_uah(struct max1726x *chip, unsigned int reg)
{
	/* 5 uVh / Rsense */
	return div_u64((u64)reg * 5000000, chip->rsns_uohm);
}

static int max1726x_signed_capacity_to_uah(struct max1726x *chip, unsigned int reg)
{
	return div_s64((s64)sign_extend32(reg, 15) * 5000000, chip->rsns_uohm);
}

static int max1726x_current_to_ua(struct max1726x *chip, unsigned int reg)
{
	/* 1.5625 uV / Rsense */
	return div_s64((s64)sign_extend32(reg, 15) * 1562500, chip->rsns_uohm);
}

static int max1726x_temp_to_decicelsius(unsigned int reg)
{
	return sign_extend32(reg, 15) * 10 / 256;	/* 1/256 degC */
}

static int max1726x_time_to_s(unsigned int reg)
{
	return reg * 5625 / 1000;		/* 5.625 s */
}

/* Power supply units to register value */

static unsigned int max1726x_uah_to_capacity(struct max1726x *chip, int uah)
{
	return min_t(u64, div_u64((u64)uah * chip->rsns_uohm, 5000000), U16_MAX);
}

static unsigned int max1726x_ua_to_current(struct max1726x *chip, int ua)
{
	return min_t(u64, div_u64((u64)ua * chip->rsns_uohm, 1562500), U16_MAX);
}

static int max1726x_read(struct max1726x *chip, unsigned int reg, unsigned int *val)
{
	return regmap_read(chip->regmap, reg, val);
}

static int max1726x_get_status(struct max1726x *chip, int *status)
{
	unsigned int full, now, reg;
	int supplied, ret;

	/* With a charger linked through "power-supplies", trust it first */
	supplied = power_supply_am_i_supplied(chip->battery);
	if (supplied == 0) {
		*status = POWER_SUPPLY_STATUS_DISCHARGING;
		return 0;
	}

	ret = max1726x_read(chip, MAX1726X_AVGCURRENT, &reg);
	if (ret)
		return ret;
	ret = max1726x_read(chip, MAX1726X_FULLCAPREP, &full);
	if (ret)
		return ret;
	ret = max1726x_read(chip, MAX1726X_REPCAP, &now);
	if (ret)
		return ret;

	/*
	 * The gauge detects the end of charge itself and then sets RepCap to
	 * FullCapRep. Without a linked charger (supplied < 0) only call it
	 * full while no current flows out of the battery.
	 */
	if (now + MAX1726X_FULL_THRESHOLD >= full &&
	    (supplied > 0 || sign_extend32(reg, 15) >= 0))
		*status = POWER_SUPPLY_STATUS_FULL;
	else if (sign_extend32(reg, 15) > 0)
		*status = POWER_SUPPLY_STATUS_CHARGING;
	else if (supplied > 0)
		*status = POWER_SUPPLY_STATUS_NOT_CHARGING;
	else
		*status = POWER_SUPPLY_STATUS_DISCHARGING;

	return 0;
}

static int max1726x_get_health(struct max1726x *chip, int *health)
{
	struct power_supply_battery_info *info = chip->info;
	unsigned int reg;
	int uv, temp, ret;

	*health = POWER_SUPPLY_HEALTH_GOOD;
	if (!info)
		return 0;

	ret = max1726x_read(chip, MAX1726X_AVGVCELL, &reg);
	if (ret)
		return ret;
	uv = max1726x_voltage_to_uv(reg);
	if (info->voltage_min_design_uv > 0 && uv < info->voltage_min_design_uv) {
		*health = POWER_SUPPLY_HEALTH_DEAD;
		return 0;
	}

	ret = max1726x_read(chip, MAX1726X_VCELL, &reg);
	if (ret)
		return ret;
	uv = max1726x_voltage_to_uv(reg);
	if (info->voltage_max_design_uv > 0 &&
	    uv > info->voltage_max_design_uv + MAX1726X_VMAX_TOLERANCE_UV) {
		*health = POWER_SUPPLY_HEALTH_OVERVOLTAGE;
		return 0;
	}

	ret = max1726x_read(chip, MAX1726X_TEMP, &reg);
	if (ret)
		return ret;
	temp = max1726x_temp_to_decicelsius(reg) / 10;
	if (temp <= info->temp_alert_min)
		*health = POWER_SUPPLY_HEALTH_COLD;
	else if (temp >= info->temp_alert_max)
		*health = POWER_SUPPLY_HEALTH_OVERHEAT;

	return 0;
}

static const enum power_supply_property max1726x_battery_props[] = {
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_HEALTH,
	POWER_SUPPLY_PROP_CAPACITY,
	POWER_SUPPLY_PROP_VOLTAGE_NOW,
	POWER_SUPPLY_PROP_VOLTAGE_AVG,
	POWER_SUPPLY_PROP_VOLTAGE_OCV,
	POWER_SUPPLY_PROP_VOLTAGE_MAX,
	POWER_SUPPLY_PROP_VOLTAGE_MIN_DESIGN,
	POWER_SUPPLY_PROP_CURRENT_NOW,
	POWER_SUPPLY_PROP_CURRENT_AVG,
	POWER_SUPPLY_PROP_CHARGE_NOW,
	POWER_SUPPLY_PROP_CHARGE_FULL,
	POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN,
	POWER_SUPPLY_PROP_CHARGE_COUNTER,
	POWER_SUPPLY_PROP_TEMP,
	POWER_SUPPLY_PROP_TIME_TO_EMPTY_AVG,
	POWER_SUPPLY_PROP_TIME_TO_FULL_AVG,
	POWER_SUPPLY_PROP_MODEL_NAME,
	POWER_SUPPLY_PROP_MANUFACTURER,
};

static int max1726x_get_property(struct power_supply *psy,
				 enum power_supply_property psp,
				 union power_supply_propval *val)
{
	struct max1726x *chip = power_supply_get_drvdata(psy);
	unsigned int reg;
	int ret = 0;

	switch (psp) {
	case POWER_SUPPLY_PROP_STATUS:
		return max1726x_get_status(chip, &val->intval);
	case POWER_SUPPLY_PROP_HEALTH:
		return max1726x_get_health(chip, &val->intval);
	case POWER_SUPPLY_PROP_PRESENT:
		ret = max1726x_read(chip, MAX1726X_STATUS, &reg);
		val->intval = !(reg & MAX1726X_STATUS_BST);
		break;
	case POWER_SUPPLY_PROP_CAPACITY:
		ret = max1726x_read(chip, MAX1726X_REPSOC, &reg);
		val->intval = min(reg >> 8, 100U);	/* 1/256 % */
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		ret = max1726x_read(chip, MAX1726X_VCELL, &reg);
		val->intval = max1726x_voltage_to_uv(reg);
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_AVG:
		ret = max1726x_read(chip, MAX1726X_AVGVCELL, &reg);
		val->intval = max1726x_voltage_to_uv(reg);
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_OCV:
		ret = max1726x_read(chip, MAX1726X_VFOCV, &reg);
		val->intval = max1726x_voltage_to_uv(reg);
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_MAX:
		/* Highest voltage seen since power-up */
		ret = max1726x_read(chip, MAX1726X_MAXMINVOLT, &reg);
		val->intval = FIELD_GET(MAX1726X_ALRTTH_MAX, reg) * 20000;
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_MIN_DESIGN:
		ret = max1726x_read(chip, MAX1726X_VEMPTY, &reg);
		val->intval = FIELD_GET(MAX1726X_VEMPTY_VE, reg) * 10000;
		break;
	case POWER_SUPPLY_PROP_CURRENT_NOW:
		ret = max1726x_read(chip, MAX1726X_CURRENT, &reg);
		val->intval = max1726x_current_to_ua(chip, reg);
		break;
	case POWER_SUPPLY_PROP_CURRENT_AVG:
		ret = max1726x_read(chip, MAX1726X_AVGCURRENT, &reg);
		val->intval = max1726x_current_to_ua(chip, reg);
		break;
	case POWER_SUPPLY_PROP_CHARGE_NOW:
		ret = max1726x_read(chip, MAX1726X_REPCAP, &reg);
		val->intval = max1726x_capacity_to_uah(chip, reg);
		break;
	case POWER_SUPPLY_PROP_CHARGE_FULL:
		ret = max1726x_read(chip, MAX1726X_FULLCAPREP, &reg);
		val->intval = max1726x_capacity_to_uah(chip, reg);
		break;
	case POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN:
		ret = max1726x_read(chip, MAX1726X_DESIGNCAP, &reg);
		val->intval = max1726x_capacity_to_uah(chip, reg);
		break;
	case POWER_SUPPLY_PROP_CHARGE_COUNTER:
		ret = max1726x_read(chip, MAX1726X_QH, &reg);
		val->intval = max1726x_signed_capacity_to_uah(chip, reg);
		break;
	case POWER_SUPPLY_PROP_TEMP:
		ret = max1726x_read(chip, MAX1726X_TEMP, &reg);
		val->intval = max1726x_temp_to_decicelsius(reg);
		break;
	case POWER_SUPPLY_PROP_TIME_TO_EMPTY_AVG:
		ret = max1726x_read(chip, MAX1726X_TTE, &reg);
		val->intval = max1726x_time_to_s(reg);
		break;
	case POWER_SUPPLY_PROP_TIME_TO_FULL_AVG:
		ret = max1726x_read(chip, MAX1726X_TTF, &reg);
		val->intval = max1726x_time_to_s(reg);
		break;
	case POWER_SUPPLY_PROP_MODEL_NAME:
		val->strval = "MAX17260";
		break;
	case POWER_SUPPLY_PROP_MANUFACTURER:
		val->strval = "Maxim Integrated";
		break;
	default:
		return -EINVAL;
	}

	return ret;
}

static const struct power_supply_desc max1726x_battery_desc = {
	.name = "max17260",
	.type = POWER_SUPPLY_TYPE_BATTERY,
	.properties = max1726x_battery_props,
	.num_properties = ARRAY_SIZE(max1726x_battery_props),
	.get_property = max1726x_get_property,
};

/*
 * Load the EZ battery model after a power-on reset of the gauge, following
 * Maxim's software implementation guide (and the vendor driver's option 1).
 * The model stays loaded while the gauge has power, so this normally runs
 * only once, after the battery is connected.
 */
static int max1726x_load_ez_model(struct max1726x *chip)
{
	struct power_supply_battery_info *info = chip->info;
	struct regmap *map = chip->regmap;
	unsigned int status, hibcfg, val;
	int ret, ret2;

	ret = regmap_read(map, MAX1726X_STATUS, &status);
	if (ret)
		return ret;
	if (!(status & MAX1726X_STATUS_POR))
		return 0;

	if (!info || info->charge_full_design_uah <= 0) {
		dev_warn(chip->dev,
			 "no charge-full-design-microamp-hours in monitored-battery, keeping the gauge's default model\n");
		return 0;
	}

	ret = regmap_read_poll_timeout(map, MAX1726X_FSTAT, val,
				       !(val & MAX1726X_FSTAT_DNR),
				       10000, 1000000);
	if (ret)
		return dev_err_probe(chip->dev, ret, "gauge data not ready\n");

	/* Leave hibernate while the model loads */
	ret = regmap_read(map, MAX1726X_HIBCFG, &hibcfg);
	if (ret)
		return ret;
	ret = regmap_write(map, MAX1726X_SOFT_WAKEUP, MAX1726X_SOFT_WAKEUP_WAKE);
	if (ret)
		return ret;
	ret = regmap_write(map, MAX1726X_HIBCFG, 0);
	if (ret)
		goto restore_hibernate;
	ret = regmap_write(map, MAX1726X_SOFT_WAKEUP, MAX1726X_SOFT_WAKEUP_CLEAR);
	if (ret)
		goto restore_hibernate;

	ret = regmap_write(map, MAX1726X_DESIGNCAP,
			   max1726x_uah_to_capacity(chip, info->charge_full_design_uah));
	if (ret)
		goto restore_hibernate;

	if (info->charge_term_current_ua > 0) {
		ret = regmap_write(map, MAX1726X_ICHGTERM,
				   max1726x_ua_to_current(chip, info->charge_term_current_ua));
		if (ret)
			goto restore_hibernate;
	}

	if (info->voltage_min_design_uv > 0) {
		ret = regmap_update_bits(map, MAX1726X_VEMPTY, MAX1726X_VEMPTY_VE,
					 FIELD_PREP(MAX1726X_VEMPTY_VE,
						    info->voltage_min_design_uv / 10000));
		if (ret)
			goto restore_hibernate;
	}

	val = MAX1726X_MODELCFG_REFRESH;
	if (info->constant_charge_voltage_max_uv > MAX1726X_VCHG_THRESHOLD_UV)
		val |= MAX1726X_MODELCFG_VCHG;
	ret = regmap_write(map, MAX1726X_MODELCFG, val);
	if (ret)
		goto restore_hibernate;

	ret = regmap_read_poll_timeout(map, MAX1726X_MODELCFG, val,
				       !(val & MAX1726X_MODELCFG_REFRESH),
				       10000, 1000000);
	if (ret)
		dev_err(chip->dev, "battery model did not load: %d\n", ret);

restore_hibernate:
	ret2 = regmap_write(map, MAX1726X_HIBCFG, hibcfg);
	if (ret)
		return ret;
	if (ret2)
		return ret2;

	/* Model loaded: clear POR so it isn't loaded again */
	ret = regmap_clear_bits(map, MAX1726X_STATUS, MAX1726X_STATUS_POR);
	if (ret)
		return ret;

	dev_info(chip->dev, "loaded EZ model for a %d mAh battery\n",
		 info->charge_full_design_uah / 1000);
	return 0;
}

/* Alert when the battery leaves its limits from the monitored-battery node */
static int max1726x_set_alert_thresholds(struct max1726x *chip)
{
	struct power_supply_battery_info *info = chip->info;
	unsigned int vmin = 0, vmax = U8_MAX;	/* disabled */
	s8 tmin = S8_MIN, tmax = S8_MAX;	/* disabled */
	int ret;

	if (info) {
		if (info->voltage_min_design_uv > 0)
			vmin = min(info->voltage_min_design_uv / 20000, U8_MAX);
		if (info->voltage_max_design_uv > 0)
			vmax = min((info->voltage_max_design_uv +
				    MAX1726X_VMAX_TOLERANCE_UV) / 20000, U8_MAX);
		tmin = clamp(info->temp_alert_min, S8_MIN, S8_MAX);
		tmax = clamp(info->temp_alert_max, S8_MIN, S8_MAX);
	}

	ret = regmap_write(chip->regmap, MAX1726X_VALRTTH,
			   FIELD_PREP(MAX1726X_ALRTTH_MIN, vmin) |
			   FIELD_PREP(MAX1726X_ALRTTH_MAX, vmax));
	if (ret)
		return ret;

	return regmap_write(chip->regmap, MAX1726X_TALRTTH,
			    FIELD_PREP(MAX1726X_ALRTTH_MIN, (u8)tmin) |
			    FIELD_PREP(MAX1726X_ALRTTH_MAX, (u8)tmax));
}

static irqreturn_t max1726x_irq_thread(int irq, void *data)
{
	struct max1726x *chip = data;
	unsigned int status;

	if (regmap_read(chip->regmap, MAX1726X_STATUS, &status))
		return IRQ_NONE;
	if (!(status & MAX1726X_STATUS_ALERTS))
		return IRQ_NONE;

	dev_dbg(chip->dev, "alert, status 0x%04x\n", status);

	/* Alert flags are cleared by writing 0 */
	regmap_write(chip->regmap, MAX1726X_STATUS,
		     status & ~MAX1726X_STATUS_ALERTS);

	power_supply_changed(chip->battery);

	return IRQ_HANDLED;
}

static int max1726x_probe(struct i2c_client *client)
{
	struct power_supply_config psy_cfg = {};
	struct device *dev = &client->dev;
	struct max1726x *chip;
	unsigned int devname;
	int ret;

	chip = devm_kzalloc(dev, sizeof(*chip), GFP_KERNEL);
	if (!chip)
		return -ENOMEM;

	chip->dev = dev;
	i2c_set_clientdata(client, chip);

	chip->regmap = devm_regmap_init_i2c(client, &max1726x_regmap_config);
	if (IS_ERR(chip->regmap))
		return dev_err_probe(dev, PTR_ERR(chip->regmap),
				     "failed to initialize regmap\n");

	ret = regmap_read(chip->regmap, MAX1726X_DEVNAME, &devname);
	if (ret)
		return dev_err_probe(dev, ret, "no response from the gauge\n");
	dev_dbg(dev, "DevName 0x%04x\n", devname);

	chip->rsns_uohm = MAX1726X_DEFAULT_RSNS_UOHM;
	device_property_read_u32(dev, "shunt-resistor-micro-ohms", &chip->rsns_uohm);
	if (!chip->rsns_uohm)
		return dev_err_probe(dev, -EINVAL,
				     "shunt-resistor-micro-ohms must not be 0\n");

	psy_cfg.drv_data = chip;
	psy_cfg.fwnode = dev_fwnode(dev);

	chip->battery = devm_power_supply_register(dev, &max1726x_battery_desc,
						   &psy_cfg);
	if (IS_ERR(chip->battery))
		return dev_err_probe(dev, PTR_ERR(chip->battery),
				     "failed to register battery\n");

	ret = power_supply_get_battery_info(chip->battery, &chip->info);
	if (ret) {
		dev_info(dev, "no monitored-battery, using the gauge's defaults\n");
		chip->info = NULL;
	}

	ret = max1726x_load_ez_model(chip);
	if (ret)
		return dev_err_probe(dev, ret, "failed to load the battery model\n");

	if (client->irq) {
		ret = max1726x_set_alert_thresholds(chip);
		if (ret)
			return dev_err_probe(dev, ret, "failed to set alert thresholds\n");

		/* The trigger type comes from the device tree */
		ret = devm_request_threaded_irq(dev, client->irq, NULL,
						max1726x_irq_thread, IRQF_ONESHOT,
						dev_name(dev), chip);
		if (ret)
			return dev_err_probe(dev, ret, "failed to request irq\n");

		ret = regmap_set_bits(chip->regmap, MAX1726X_CONFIG,
				      MAX1726X_CONFIG_AEN);
		if (ret)
			return dev_err_probe(dev, ret, "failed to enable alerts\n");
	}

	return 0;
}

static const struct of_device_id max1726x_of_match[] = {
	{ .compatible = "maxim,max17260" },
	{ }
};
MODULE_DEVICE_TABLE(of, max1726x_of_match);

static const struct i2c_device_id max1726x_id[] = {
	{ "max17260" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, max1726x_id);

static struct i2c_driver max1726x_driver = {
	.driver = {
		.name = "max1726x",
		.of_match_table = max1726x_of_match,
	},
	.probe = max1726x_probe,
	.id_table = max1726x_id,
};
module_i2c_driver(max1726x_driver);

MODULE_AUTHOR("Mahir Ozturk <mahir.ozturk@maximintegrated.com>");
MODULE_AUTHOR("Jason Cole <jason.cole@maximintegrated.com>");
MODULE_AUTHOR("Kerem Sahin <kerem.sahin@maximintegrated.com>");
MODULE_DESCRIPTION("Maxim MAX17260 ModelGauge m5 EZ fuel gauge driver");
MODULE_LICENSE("GPL");
