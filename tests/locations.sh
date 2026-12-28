#!/bin/sh
set -eu
cd "$(dirname "$0")/../../.."
unset DISPLAY WAYLAND_DISPLAY XAUTHORITY DBUS_SESSION_BUS_ADDRESS
export HARMONY_DESKTOP_RECOVERY=0
exec tools/private-display sh -ec '
  for root in / "$PWD"; do
    ZX_NAMESPACE_ROOT="$root" ./ziran run modules/clipboard/tests/locations.tsx
  done
'
