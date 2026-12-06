# SPDX-License-Identifier: GPL-3.0-or-later
#
# Out-of-tree build of the vendor MAX1726x fuel gauge driver. The zip is
# unpacked as it is (drivers/power/, include/linux/power/), so the driver's
# #include <linux/power/max1726x_battery.h> is found through -I.

obj-m := drivers/power/max1726x_battery.o
ccflags-y := -I$(src)/include

SRC := $(shell pwd)

all:
	$(MAKE) -C $(KERNEL_SRC) M=$(SRC)

modules_install:
	$(MAKE) -C $(KERNEL_SRC) M=$(SRC) modules_install

clean:
	$(MAKE) -C $(KERNEL_SRC) M=$(SRC) clean
