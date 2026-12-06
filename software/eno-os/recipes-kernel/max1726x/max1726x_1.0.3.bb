# SPDX-License-Identifier: GPL-3.0-or-later
SUMMARY = "Analog Devices (Maxim) MAX1726x fuel gauge driver"
DESCRIPTION = "Out-of-tree Linux driver for the MAX17260 fuel gauge, including \
the ModelGauge m5 EZ configuration that the mainline max17042 driver lacks."

# The driver has no license file; checksum its license header instead
LICENSE = "GPL-2.0-or-later"
LIC_FILES_CHKSUM = "file://drivers/power/max1726x_battery.c;beginline=9;endline=12;md5=01830bae271ad05220be062b75e9f1fd"

inherit module

# Sources from the vendor release max1726x-driver-v1.0.3.zip, unchanged and in
# their original layout. Fixes for the current kernel go in as separate .patch files.
SRC_URI = "file://drivers/power/max1726x_battery.c \
           file://include/linux/power/max1726x_battery.h \
           file://Makefile \
          "

S = "${UNPACKDIR}"

RPROVIDES:${PN} += "kernel-module-max1726x-battery"

# mdev doesn't load modules for device tree devices by itself
KERNEL_MODULE_AUTOLOAD += "max1726x_battery"
