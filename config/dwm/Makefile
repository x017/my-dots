# dwm - dynamic window manager
# See LICENSE file for copyright and license details.

include config.mk
.DEFAULT_GOAL := all

SRC = drw.c dwm.c util.c
OBJ = ${SRC:.c=.o}

# Optional embedded CUI dashboard. Configure/build dashboard/ first; see README.
ifeq ($(CUI),1)
CUI_DIR = dashboard/build/_deps/cui-src
CUI_LIB = dashboard/build/_deps/cui-build/libcui.a
OBJ += dashboard/cui-embedded.o dashboard/launcher-embedded.o
CFLAGS += -DDWM_CUI -I$(CUI_DIR)/include
LDFLAGS += $(CUI_LIB) -lXext -pthread -lm

dashboard/cui-embedded.o: dashboard/dashboard.c appearance.h dashboard/appearance_page.h dashboard/appearance_notify.h dashboard/pages.h dashboard/radio_tile.h dashboard/theme.h dashboard/ui_fonts.h dashboard/persian_font.h dashboard/desktop_controls.h dashboard/desktop_pages.h dashboard_backend.h command_run.h $(CUI_LIB)
	$(CC) -c $(CFLAGS) -DDWM_EMBEDDED_CUI -o $@ dashboard/dashboard.c

dashboard/launcher-embedded.o: dashboard/launcher.c appearance.h dashboard/launcher_shape.h dashboard/launcher_theme.h dashboard/theme.h dashboard/ui_fonts.h dashboard/persian_font.h dashboard/launcher_exec.h dashboard/launcher_apps.h dashboard/launcher_actions.h palette_protocol.h command_run.h $(CUI_LIB)
	$(CC) -c $(CFLAGS) -DDWM_EMBEDDED_CUI -o $@ dashboard/launcher.c
endif

all: dwm

.c.o:
	${CC} -c ${CFLAGS} $<

${OBJ}: config.h config.mk
dwm.o: appearance.h zen_protocol.h dock_export.h dock_protocol.h keymap_export.h keymap_protocol.h palette_protocol.h lock_screen.h dashboard_native.h dashboard_backend.h screenshot.h screenshot_dir.h screenshot_geometry.h screenshot_pixel.h screenshot_png.h
drw.o: persian_text.h

config.h:
	cp config.def.h $@

dwm: ${OBJ}
	${CC} -o $@ ${OBJ} ${LDFLAGS}

clean:
	rm -f dwm ${OBJ} dashboard/cui-embedded.o dashboard/launcher-embedded.o dwm-${VERSION}.tar.gz

dist: clean
	mkdir -p dwm-${VERSION}
	cp -R LICENSE Makefile README config.def.h config.mk\
		dwm.1 drw.h util.h appearance.h zen_protocol.h dock_export.h dock_protocol.h keymap_export.h keymap_protocol.h palette_protocol.h command_run.h lock_screen.h dashboard_backend.h dashboard_native.h ${SRC} dwm.png transient.c persian_text.h screenshot.h screenshot_dir.h screenshot_geometry.h screenshot_pixel.h screenshot_png.h dwm-${VERSION}
	cp -R dashboard dwm-${VERSION}/
	tar -cf dwm-${VERSION}.tar dwm-${VERSION}
	gzip dwm-${VERSION}.tar
	rm -rf dwm-${VERSION}

install: all
	mkdir -p ${DESTDIR}${PREFIX}/bin
	cp -f dwm ${DESTDIR}${PREFIX}/bin
	chmod 755 ${DESTDIR}${PREFIX}/bin/dwm
	mkdir -p ${DESTDIR}${MANPREFIX}/man1
	sed "s/VERSION/${VERSION}/g" < dwm.1 > ${DESTDIR}${MANPREFIX}/man1/dwm.1
	chmod 644 ${DESTDIR}${MANPREFIX}/man1/dwm.1

uninstall:
	rm -f ${DESTDIR}${PREFIX}/bin/dwm\
		${DESTDIR}${MANPREFIX}/man1/dwm.1

.PHONY: all clean dist install uninstall
