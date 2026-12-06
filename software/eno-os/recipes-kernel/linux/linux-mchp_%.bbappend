# SPDX-License-Identifier: GPL-3.0-or-later
FILESEXTRAPATHS:prepend := "${THISDIR}/files:"

# Kernel options the Meko V3 needs on top of Microchip's sama7_defconfig
SRC_URI:append:meko-v3 = " file://meko-v3.cfg"
