# SPDX-License-Identifier: GPL-3.0-or-later
SUMMARY = "Waver GUI"
DESCRIPTION = "The meko user interface, a Rust application kept in the meko \
repository next to this layer, in software/waver-gui."
LICENSE = "GPL-3.0-or-later"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/GPL-3.0-or-later;md5=1c76c4cc354acaac30ed4d5eefea7245"

# Keep in step with the version in Cargo.toml
PV = "0.1.0"

inherit cargo cargo-update-recipe-crates externalsrc

# Build from the working tree of the same repository, so there is no SRCREV
# to bump: the meko commit pins the app along with the rest of the OS.
# The build directory (B) stays out of the source tree, in WORKDIR.
EXTERNALSRC = "${@os.path.abspath(os.path.join(d.getVar('THISDIR'), '../../../waver-gui'))}"

# Bitbake can't download crates while compiling: the crates from Cargo.lock
# are listed here. After changing dependencies, regenerate it with
#   bitbake -c update_crates waver-gui
require ${BPN}-crates.inc
