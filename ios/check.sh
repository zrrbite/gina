#!/bin/sh
# Builds the app's package and runs its tests on the Mac, with Xcode or with
# the Command Line Tools alone. Nothing rings: the alarms are stand-ins.
set -e
cd "$(dirname "$0")/GinaKit"
clt=/Library/Developer/CommandLineTools
if [ "$(xcode-select -p)" = "$clt" ]; then
    # Without Xcode: SwiftUI's macros aren't there for the 27 SDK, and the
    # test macros must be pointed at.
    [ -d "$clt/SDKs/MacOSX26.sdk" ] && export SDKROOT="$clt/SDKs/MacOSX26.sdk"
    exec swift test "$@" -Xswiftc -plugin-path -Xswiftc "$clt/usr/lib/swift/host/plugins/testing"
fi
exec swift test "$@"
