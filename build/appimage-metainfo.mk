APPIMAGE_METAINFO_ID := io.github.ppet36.ArduinoEditor
APPIMAGE_METAINFO_DIR = $(APPDIR_USR)/share/metainfo

.PHONY: appimage-metainfo
appimage-metainfo: appdir
	mkdir -p "$(APPIMAGE_METAINFO_DIR)"
	sed -e 's/@VERSION@/$(AE_VERSION)/g' -e "s/@DATE@/$$(date -u +%F)/g" \
	  "../resources/$(APPIMAGE_METAINFO_ID).metainfo.xml.in" \
	  > "$(APPIMAGE_METAINFO_DIR)/$(APPIMAGE_METAINFO_ID).metainfo.xml"
