# SPDX-License-Identifier: GPL-3.0-or-later
SUMMARY = "Rootfs expanding for Eno OS"
LICENSE = "GPL-3.0-or-later"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/GPL-3.0-or-later;md5=1c76c4cc354acaac30ed4d5eefea7245"

inherit allarch

ALLOW_EMPTY:${PN} = "1"

RDEPENDS:${PN} = "util-linux-sfdisk util-linux-partx e2fsprogs-resize2fs"

pkg_postinst_ontarget:${PN}() {
    root=$(sed -n 's/.*root=\([^ ]*\).*/\1/p' /proc/cmdline)   # /dev/mmcblk0p2
    disk=${root%p*}                                            # /dev/mmcblk0
    part=${root##*p}                                           # 2
    echo ", +" | sfdisk --no-reread -N $part $disk
    partx -u $disk
    resize2fs $root
}
