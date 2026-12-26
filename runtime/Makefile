# Build natively on NetBSD; imported libraries/fonts are separate prerequisites.
CC?=cc
CFLAGS?=-O2
WARN=-Wall -Wextra -Werror
X11_CPPFLAGS?=-I/usr/X11R7/include
X11_LDFLAGS?=-L/usr/X11R7/lib -Wl,-rpath,/usr/X11R7/lib
BUILDDIR?=build
PROGRAMS=$(BUILDDIR)/session-guard $(BUILDDIR)/x11-check $(BUILDDIR)/shell-handoff $(BUILDDIR)/save-session $(BUILDDIR)/stop-sessions $(BUILDDIR)/drop-bridge $(BUILDDIR)/desktop-sound $(BUILDDIR)/cdromd $(BUILDDIR)/recorder-audio.so $(BUILDDIR)/videod-local.so $(BUILDDIR)/videod-peer.so $(BUILDDIR)/videoin-x11.so
all: $(PROGRAMS)
$(BUILDDIR):
	mkdir -p $(BUILDDIR)
$(BUILDDIR)/session-guard: libexec/session-guard.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) $(WARN) libexec/session-guard.c -o $@
$(BUILDDIR)/x11-check: libexec/x11-check.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) $(WARN) $(X11_CPPFLAGS) libexec/x11-check.c $(X11_LDFLAGS) -lX11 -o $@
$(BUILDDIR)/shell-handoff: libexec/shell-handoff.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) $(WARN) libexec/shell-handoff.c -o $@
$(BUILDDIR)/save-session: libexec/save-session.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) $(WARN) $(X11_CPPFLAGS) libexec/save-session.c $(X11_LDFLAGS) -lX11 -o $@
$(BUILDDIR)/stop-sessions: libexec/stop-sessions.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) $(WARN) libexec/stop-sessions.c -lkvm -o $@
$(BUILDDIR)/drop-bridge: libexec/drop-bridge.c libexec/drop-files.h
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) $(WARN) $(X11_CPPFLAGS) libexec/drop-bridge.c $(X11_LDFLAGS) -lX11 -o $@
$(BUILDDIR)/desktop-sound: libexec/desktop-sound.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) $(WARN) $(X11_CPPFLAGS) libexec/desktop-sound.c $(X11_LDFLAGS) -lX11 -o $@
$(BUILDDIR)/cdromd: libexec/cdromd.c
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) $(WARN) libexec/cdromd.c -o $@ -lutil
$(BUILDDIR)/videoin-x11.so: libexec/videoin-x11.c
$(BUILDDIR)/recorder-audio.so: libexec/recorder-audio.c
$(BUILDDIR)/videod-local.so: libexec/videod-local.c
$(BUILDDIR)/videod-peer.so: libexec/videod-peer.c libexec/videod-capture.c libexec/videod-evo.c libexec/videod-capture.h
$(BUILDDIR)/recorder-audio.so $(BUILDDIR)/videod-local.so $(BUILDDIR)/videod-peer.so $(BUILDDIR)/videoin-x11.so: libexec/irix-n32.ld
	mkdir -p $(BUILDDIR)
	name=$$(basename "$@" .so); extra=; flags=; \
	    if [ "$$name" = videod-peer ]; then extra="libexec/videod-capture.c libexec/videod-evo.c"; fi; \
	    if [ "$$name" = videoin-x11 ]; then flags="$(X11_CPPFLAGS) -mhard-float"; fi; \
	    $(CC) $(CFLAGS) $(WARN) $$flags -EB -mabi=n32 -march=mips3 -mabicalls -G0 -fPIC \
	    -ffreestanding -fno-stack-protector -shared -nostdlib -Wl,-m,elf32btsmip,--oformat,elf32-ntradbigmips \
	    -Wl,--build-id=none,-T,libexec/irix-n32.ld,-soname,$$name.so libexec/$$name.c $$extra -o $@
install: all
	BUILDDIR=$(BUILDDIR) sh ./install.sh
clean:
	rm -f $(PROGRAMS)
