package=qrencode
$(package)_version=4.1.1
$(package)_download_path=https://github.com/fukuchi/libqrencode/archive/refs/tags/
$(package)_file_name=v$($(package)_version).tar.gz
$(package)_sha256_hash=5385bc1b8c2f20f3b91d258bf8ccc8cf62023935df2d2676b5b67049f31a049c
$(package)_extract_dirname=libqrencode-$($(package)_version)

define $(package)_set_vars
$(package)_config_opts=--disable-shared -without-tools --disable-sdltest
$(package)_config_opts_linux=--with-pic
endef

# qrencode.c returns the bare VERSION macro, which older autoheader emitted into
# config.h. Current autoconf only defines PACKAGE_VERSION, so the identifier is
# undeclared. Both macros carry the same string ("4.1.1").
define $(package)_preprocess_cmds
  sed -i.bak 's/return VERSION;/return PACKAGE_VERSION;/' qrencode.c && \
  ./autogen.sh
endef

define $(package)_config_cmds
  $($(package)_autoconf)
endef

define $(package)_build_cmds
  $(MAKE)
endef

define $(package)_stage_cmds
  $(MAKE) DESTDIR=$($(package)_staging_dir) install
endef