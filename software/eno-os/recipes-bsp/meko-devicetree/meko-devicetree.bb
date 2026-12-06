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
SRC_URI += "file://Documentation/devicetree/bindings/power/supply/maxim,max17260.yaml"

# Warnings we accept, one per line: almost all come from Microchip's
# sama7d65.dtsi using compatibles its kernel's bindings don't list yet.
# Only warnings NOT in this list are reported. To update it after a kernel
# update, copy ${B}/dt-validate-current.txt (written by every run) over it.
SRC_URI += "file://dt-validate-known.txt"

do_dt_validate() {
    our_bindings=${UNPACKDIR}/Documentation/devicetree/bindings
    known=${UNPACKDIR}/dt-validate-known.txt

    # Put our bindings into a copy of the kernel's, as if they were part of
    # it: dt-doc-validate only resolves a $ref within the tree the binding
    # sits in (e.g. /schemas/power/supply/power-supply.yaml)
    bindings=${B}/bindings
    rm -rf $bindings
    cp -r ${STAGING_KERNEL_DIR}/Documentation/devicetree/bindings $bindings
    (cd $our_bindings && find . -name '*.yaml') > ${B}/our-bindings.txt
    cp -r $our_bindings/. $bindings/

    # Our bindings must themselves be valid binding documents
    for yaml in $(cat ${B}/our-bindings.txt); do
        out=$(dt-doc-validate $bindings/$yaml 2>&1) || bbfatal "invalid binding $yaml: $out"
        if [ -n "$out" ]; then
            bbwarn "binding check for $(basename $yaml): $out"
        fi
    done

    dt-mk-schema -j $bindings > ${B}/processed-schema.json

    rm -f ${B}/dt-validate.log
    for dtb in ${B}/*.dtb; do
        dt-validate -s ${B}/processed-schema.json "$dtb" >> ${B}/dt-validate.log 2>&1 \
            || bbfatal "dt-validate failed on $dtb, see ${B}/dt-validate.log"
    done

    # One line per problem (the first line of each message), without the
    # build path, so the list doesn't depend on where the build runs
    sed -n "s|^${B}/||p" ${B}/dt-validate.log | sort -u > ${B}/dt-validate-current.txt

    new=$(grep -vxF -f $known ${B}/dt-validate-current.txt || true)
    if [ -n "$new" ]; then
        bbwarn "New device tree warnings (details in ${B}/dt-validate.log):
$new"
    fi

    gone=$(grep -vxF -f ${B}/dt-validate-current.txt $known || true)
    if [ -n "$gone" ]; then
        bbwarn "These known device tree warnings no longer occur; remove them from dt-validate-known.txt:
$gone"
    fi
}
addtask dt_validate after do_compile before do_install
