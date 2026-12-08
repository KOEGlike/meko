# SPDX-License-Identifier: GPL-3.0-or-later
SUMMARY = "Image config for Eno OS"
LICENSE = "GPL-3.0-or-later"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/GPL-3.0-or-later;md5=1c76c4cc354acaac30ed4d5eefea7245"

inherit core-image

IMAGE_INSTALL = "packagegroup-core-boot ${CORE_IMAGE_EXTRA_INSTALL}"
IMAGE_INSTALL += "waver-gui"
# Weston, started at boot by its init script; it launches waver-gui
IMAGE_INSTALL += "weston weston-init"
IMAGE_FEATURES += "allow-empty-password allow-root-login empty-root-password"
IMAGE_FEATURES += "package-management"
