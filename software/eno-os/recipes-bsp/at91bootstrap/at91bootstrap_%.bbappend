FILESEXTRAPATHS:prepend := "${THISDIR}/files:"

SRC_URI:append:meko-v3 = " file://meko_v3_defconfig"

do_configure:prepend:meko-v3(){
    cp ${UNPACKDIR}/meko_v3_defconfig ${B}/.config
}