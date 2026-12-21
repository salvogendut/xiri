#!/bin/sh
# Select this session as the native desktop user via $HOME/.xsession.
# Native xdm supplies HOME, groups, DISPLAY and X authority.
# Keep the SGI desktop on loopback TCP. The Octane demo launcher checks
# the local Unix socket separately before choosing it for a GLX client.
# Xdm's local-display authority entries also cover the loopback connection.
case "${DISPLAY:-}" in
    :*) DISPLAY="127.0.0.1$DISPLAY"; export DISPLAY;;
esac
exec /usr/local/bin/xiri-session
