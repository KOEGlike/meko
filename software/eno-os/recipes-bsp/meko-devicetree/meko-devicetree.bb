# SPDX-License-Identifier: GPL-3.0-or-later
SUMMARY = "Device tree for the Meko V3"
LICENSE = "GPL-2.0-or-later | MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

inherit devicetree

COMPATIBLE_MACHINE = "^meko-v3$"

SRC_URI = "file://at91-meko-v3.dts \
           file://meko-v3-common.dtsi \
           file://meko-v3-power.dtsi"

# devicetree.bbclass throws away dtc's warnings when compilation succeeds.
# Re-run dtc on the preprocessed files so its checks show up as BitBake warnings.
do_dtc_check() {
    for pp in ${B}/*.dts.pp; do
        out=$(dtc -I dts -O dtb -o /dev/null -@ "$pp" 2>&1) || bbfatal "dtc failed on $pp: $out"
        if [ -n "$out" ]; then
            bbwarn "dtc warnings for $(basename $pp .pp):
$out"
        fi
    done
}
addtask dtc_check after do_compile before do_install
