# SPDX-License-Identifier: GPL-3.0-or-later
# Weston as a kiosk: one fullscreen app (waver-gui), rendered on the CPU
FILESEXTRAPATHS:prepend := "${THISDIR}/files:"

# Our weston.ini replaces the one from oe-core
SRC_URI += "file://weston.ini"

# The device shouldn't blank the screen on its own
PACKAGECONFIG:append = " no-idle-timeout"

do_install:append() {
	# Options for weston on its command line, read by /etc/init.d/weston.
	# pixman renders on the CPU: there's no OpenGL ES GPU.
	echo 'OPTARGS="--renderer=pixman"' > ${D}${sysconfdir}/default/weston
}
