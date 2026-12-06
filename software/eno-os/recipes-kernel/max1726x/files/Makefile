# SPDX-License-Identifier: GPL-3.0-or-later
#
# Out-of-tree build of the MAX17260 fuel gauge driver, kept in the vendor
# release's layout (drivers/power/).

obj-m := drivers/power/max1726x_battery.o

SRC := $(shell pwd)

all:
	$(MAKE) -C $(KERNEL_SRC) M=$(SRC)

modules_install:
	$(MAKE) -C $(KERNEL_SRC) M=$(SRC) modules_install

clean:
	$(MAKE) -C $(KERNEL_SRC) M=$(SRC) clean
