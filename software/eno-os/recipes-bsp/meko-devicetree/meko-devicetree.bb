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

# Check the compiled device tree against the YAML bindings, like the kernel's
# "make dtbs_check": the kernel's own bindings plus those of our out-of-tree
# drivers, which keep them next to their sources in the kernel's layout.
DEPENDS += "python3-dtschema-native"

FILESEXTRAPATHS:prepend := "${THISDIR}/../../recipes-kernel/max1726x/files:"
SRC_URI += "file://Documentation/devicetree/bindings/power/supply/maxim,max1726x.yaml"

do_dt_validate() {
    kernel_bindings=${STAGING_KERNEL_DIR}/Documentation/devicetree/bindings
    our_bindings=${UNPACKDIR}/Documentation/devicetree/bindings

    # Our bindings must themselves be valid binding documents
    for yaml in $(find $our_bindings -name '*.yaml'); do
        out=$(dt-doc-validate -u $kernel_bindings "$yaml" 2>&1) || bbfatal "invalid binding $yaml: $out"
        [ -n "$out" ] && bbwarn "binding check for $(basename $yaml): $out"
    done

    dt-mk-schema -j $kernel_bindings $our_bindings > ${B}/processed-schema.json

    for dtb in ${B}/*.dtb; do
        out=$(dt-validate -s ${B}/processed-schema.json "$dtb" 2>&1) || bbfatal "dt-validate failed on $dtb: $out"
        if [ -n "$out" ]; then
            bbwarn "dt-validate warnings for $(basename $dtb):
$out"
        fi
    done
}
addtask dt_validate after do_compile before do_install
