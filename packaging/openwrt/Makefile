# OpenWrt package Makefile (Tier 3 / unverified on target router hardware)
include $(TOPDIR)/rules.mk

PKG_NAME:=ricoh-universal-ddst-driver
PKG_VERSION:=0.3.0
PKG_RELEASE:=1
PKG_LICENSE:=MIT GPL-2.0-or-later
PKG_LICENSE_FILES:=LICENSE

include $(INCLUDE_DIR)/package.mk

define Package/$(PKG_NAME)
  SECTION:=net
  CATEGORY:=Network
  SUBMENU:=Printing
  TITLE:=Ricoh DDST/GDI/LHPL CUPS filters & ricoh-probe
  DEPENDS:=+libcups +jbigkit
  URL:=https://github.com/ankitsingh99/ricoh-universal-ddst-driver
endef

define Build/Compile
	$(MAKE) -C $(PKG_BUILD_DIR) \
		CC="$(TARGET_CC)" \
		CFLAGS="$(TARGET_CFLAGS) -Os -Wall -Wextra" \
		all
endef

define Package/$(PKG_NAME)/install
	$(INSTALL_DIR) $(1)/usr/lib/cups/filter $(1)/usr/bin $(1)/usr/share/cups/model
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/rastertoricohddst $(1)/usr/lib/cups/filter/
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/rastertoricohjbig $(1)/usr/lib/cups/filter/
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/rastertoricohlhpl $(1)/usr/lib/cups/filter/
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/rastertoricohgdi $(1)/usr/lib/cups/filter/
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/ricoh-probe $(1)/usr/bin/
	$(INSTALL_DATA) $(PKG_BUILD_DIR)/ppd/*.ppd $(1)/usr/share/cups/model/
endef

$(eval $(call BuildPackage,$(PKG_NAME)))
