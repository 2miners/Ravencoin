packages:=boost openssl libevent zeromq
# native_ccache dropped: ccache 3.3.4 (2017) does not configure with current
# toolchains and nothing in depends actually references it.
# Do NOT drop it by overriding native_packages on the command line instead —
# that also discards the `native_packages +=` lines in Makefile (lines 96/99),
# which silently takes native_protobuf with it and breaks the protobuf build.
native_packages := native_b2

qt_native_packages = native_protobuf
qt_packages = qrencode protobuf

qt_x86_64_linux_packages:=qt expat dbus libxcb xcb_proto libXau xproto freetype fontconfig libxkbcommon
qt_i686_linux_packages:=$(qt_x86_64_linux_packages)
qt_arm_linux_packages:=$(qt_x86_64_linux_packages)
qt_aarch64_linux_packages:=$(qt_x86_64_linux_packages)

qt_darwin_packages=qt
qt_mingw32_packages=qt

wallet_packages=bdb

upnp_packages=miniupnpc

# native_biplist / native_ds_store / native_mac_alias are only used by
# `make deploy` to lay out the .dmg. They are Python 2-era packages that invoke
# a bare `python`, which no longer exists on this system, and nothing in the
# raven-qt/ravend build needs them. Re-enable if you want depends to build the
# .dmg itself.
darwin_native_packages =

ifneq ($(build_os),darwin)
darwin_native_packages += native_cctools native_libtapi native_cdrkit native_libdmg-hfsplus native_clang
endif
