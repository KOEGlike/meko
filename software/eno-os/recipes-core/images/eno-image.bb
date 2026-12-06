SUMMARY = "Image config for Eno OS"
LICENSE = "GPL-2.0-or-later | MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

inherit core-image

IMAGE_INSTALL = "packagegroup-core-boot ${CORE_IMAGE_EXTRA_INSTALL}"
IMAGE_FEATURES += "allow-empty-password allow-root-login empty-root-password"
IMAGE_FEATURES += "package-management"
