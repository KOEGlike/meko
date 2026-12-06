# SPDX-License-Identifier: GPL-3.0-or-later
SUMMARY = "Maxim MAX17260 fuel gauge driver"
DESCRIPTION = "Out-of-tree Linux driver for the MAX17260 fuel gauge, based on \
the Analog Devices (Maxim) max1726x driver v1.0.3 and reworked for Linux 6.18. \
Unlike the mainline max17042 driver it loads the ModelGauge m5 EZ battery \
model, from the battery node the device tree's monitored-battery points to."

# The SPDX line at the top of the driver (GPL version 2 or any later
# version, as the vendor's license text said)
LICENSE = "GPL-2.0-or-later"
LIC_FILES_CHKSUM = "file://drivers/power/max1726x_battery.c;beginline=1;endline=1;md5=7226e442a172bcf25807246d7ef1eba1"

inherit module

# Our version of the driver from the vendor release max1726x-driver-v1.0.3.zip,
# in its original layout; its platform-data header is no longer needed
SRC_URI = "file://drivers/power/max1726x_battery.c \
           file://Makefile \
          "

S = "${UNPACKDIR}"

RPROVIDES:${PN} += "kernel-module-max1726x-battery"

# mdev doesn't load modules for device tree devices by itself
KERNEL_MODULE_AUTOLOAD += "max1726x_battery"
