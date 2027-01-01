CC ?= cc
BUILD_DIR ?= build
CFLAGS ?= -Os -std=c99 -Wall -Wextra -Werror
.PHONY: all test preview clean overlay
all: $(BUILD_DIR)/nexus
$(BUILD_DIR)/nexus: src/nexus.c
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@
test: $(BUILD_DIR)/nexus
	$(CC) $(CFLAGS) tests/live.c -o $(BUILD_DIR)/live-test
	$(BUILD_DIR)/live-test
	$(BUILD_DIR)/nexus test
	python3 -m unittest discover -s tests -v
preview: $(BUILD_DIR)/nexus
	mkdir -p $(BUILD_DIR)/preview
	for page in 0 1 2 3 4 5 6; do $(BUILD_DIR)/nexus preview $(BUILD_DIR)/preview/page-$$page.ppm $$page 0 0 || exit; done
overlay: $(BUILD_DIR)/nexus
	test -n "$(DESTDIR)"
	install -D -m 755 $(BUILD_DIR)/nexus "$(DESTDIR)/usr/bin/nexus"
	install -D -m 755 overlay/etc/init.d/S98nexus "$(DESTDIR)/etc/init.d/S98nexus"
	install -D -m 755 overlay/usr/sbin/nexus-devices "$(DESTDIR)/usr/sbin/nexus-devices"
clean:
	rm -rf $(BUILD_DIR)
