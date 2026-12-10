POTFILE := $(LOCDIR_SRC)/$(DOMAIN).pot
LOCALIZATION_SOURCES := $(wildcard $(SOURCE_DIR)/*.cpp $(SOURCE_DIR)/*.mm)

# Keep the existing template (and its timestamp) when only the generation date changes.
.PHONY: update-po
update-po:
	@set -eu; \
	tmp=$$(mktemp -d "$(LOCDIR_SRC)/.update-po.XXXXXX"); \
	trap 'rm -rf "$$tmp"' EXIT; \
	xgettext --language=C++ --keyword=_ --from-code=UTF-8 \
	  --no-location --sort-output -o "$$tmp/messages.pot" $(LOCALIZATION_SOURCES); \
	template="$$tmp/messages.pot"; \
	if [ -f "$(POTFILE)" ]; then \
	  sed '/^"POT-Creation-Date:/d' "$(POTFILE)" > "$$tmp/old"; \
	  sed '/^"POT-Creation-Date:/d' "$$template" > "$$tmp/new"; \
	  if cmp -s "$$tmp/old" "$$tmp/new"; then template="$(POTFILE)"; fi; \
	fi; \
	for locale in $(LOCALES); do \
	  po="$(LOCDIR_SRC)/$$locale.po"; \
	  if [ -f "$$po" ]; then \
	    msgmerge --quiet --no-location --sort-output -o "$$tmp/$$locale.po" "$$po" "$$template"; \
	  else \
	    msginit --no-translator --locale="$$locale" -i "$$template" -o "$$tmp/$$locale.po"; \
	  fi; \
	done; \
	if [ "$$template" != "$(POTFILE)" ]; then mv "$$template" "$(POTFILE)"; fi; \
	for locale in $(LOCALES); do \
	  po="$(LOCDIR_SRC)/$$locale.po"; \
	  if ! cmp -s "$$po" "$$tmp/$$locale.po"; then mv "$$tmp/$$locale.po" "$$po"; fi; \
	done
