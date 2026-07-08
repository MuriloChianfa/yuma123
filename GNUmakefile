# Bootstrap: GNU make loads this file before Makefile.
PREFIX     ?= $(HOME)/.local/yangcli
SHIM_DIR   ?= $(HOME)/.local/bin
SHIM_TOOLS ?= yangcli yangdump yangdiff

ifeq ($(wildcard config.status),)
$(info Configuring with prefix $(PREFIX) ...)
_ := $(shell ./configure \
  CFLAGS='-g -O0' \
  CXXFLAGS='-g -O0' \
  --prefix='$(PREFIX)' \
  --sysconfdir='$(PREFIX)/etc' \
  --with-persistent-directory='$(PREFIX)/var/lib/yuma' \
  --enable-shared)
endif

include Makefile

.PHONY: install-shims
install-shims:
	@mkdir -p '$(SHIM_DIR)'
	@for tool in $(SHIM_TOOLS); do \
	  bin='$(PREFIX)/bin/'"$$tool"; \
	  [ -x "$$bin" ] || { echo "skip $$tool (not built)"; continue; }; \
	  target='$(SHIM_DIR)/'"$$tool"; \
	  { \
	    echo '#!/usr/bin/env bash'; \
	    echo 'PREFIX="$${YUMA123_PREFIX:-$(PREFIX)}"'; \
	    echo 'YANGCLI="$$PREFIX/bin/'"$$tool"'";'; \
	    echo 'MODPATH="$$PREFIX/share/yuma/modules/ietf"'; \
	    echo 'MODPATH+=":$$PREFIX/share/yuma/modules/ietf-derived"'; \
	    echo 'MODPATH+=":$$PREFIX/share/yuma/modules/ietf-draft"'; \
	    echo 'MODPATH+=":$$PREFIX/share/yuma/modules/ietf-expired"'; \
	    echo 'MODPATH+=":$$PREFIX/share/yuma/modules/netconfcentral"'; \
	    echo 'MODPATH+=":$$PREFIX/share/yuma/modules/yuma123"'; \
	    echo '[[ -n "$${EXTRA_YUMA_MODPATH:-}" ]] && MODPATH="$$EXTRA_YUMA_MODPATH:$$MODPATH"'; \
	    echo 'export LD_LIBRARY_PATH="$$PREFIX/lib$${LD_LIBRARY_PATH:+:$$LD_LIBRARY_PATH}"'; \
	    echo 'export YUMA_MODPATH="$$MODPATH"'; \
	    echo 'if [[ ! -x "$$YANGCLI" ]]; then'; \
	    echo '  echo "'"$$tool"' not found at $$YANGCLI" >&2'; \
	    echo '  echo "Build: cd yuma123-git && make && make install && make install-shims" >&2'; \
	    echo '  exit 1'; \
	    echo 'fi'; \
	    echo 'exec "$$YANGCLI" "$$@"'; \
	  } > "$$target"; \
	  chmod +x "$$target"; \
	  echo "installed $$target"; \
	done
	@hash -r || true
