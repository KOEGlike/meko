# SPDX-License-Identifier: GPL-3.0-or-later
FILESEXTRAPATHS:prepend := "${THISDIR}/${PN}:"
FILESEXTRAPATHS:prepend := "${THISDIR}/../meko-devicetree/files:"

# Only change in U-Boot's own files: put the board into the AT91 board list
SRC_URI:append:meko-v3 = " file://0001-arm-at91-add-Meko-V3-to-the-board-list.patch"

# The board itself: plain files in u-boot-mchp/meko-v3/, laid out like the
# U-Boot source tree, copied over it after unpacking
SRC_URI:append:meko-v3 = " file://meko-v3"

# Device tree parts shared with Linux (recipes-bsp/meko-devicetree)
SRC_URI:append:meko-v3 = " file://meko-v3-common.dtsi"

meko_add_board_files() {
    cp -r ${UNPACKDIR}/meko-v3/. ${S}/
    cp ${UNPACKDIR}/meko-v3-common.dtsi ${S}/arch/arm/dts/
}
do_patch[prefuncs] += "meko_add_board_files"
