
all: build/pb626-hid-ui
build/pb626-hid-ui: src/pb626-hid-ui.c src/hid-keyboard.c build/libkaarne-ui.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $(shell $(PKG_CONFIG) --cflags atspi-2 gio-2.0 xi xkbcommon) $(LDFLAGS) src/pb626-hid-ui.c build/libkaarne-ui.a $(UI_LIBS) $(shell $(PKG_CONFIG) --libs atspi-2 gio-2.0 xi xkbcommon) -lm -o $@
install: install-pb626-hid
.PHONY: install-pb626-hid
install-pb626-hid: build/pb626-hid-ui
	install -Dm755 build/pb626-hid-ui $(DESTDIR)$(PREFIX)/libexec/pb626/hid-ui
