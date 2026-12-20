#!/bin/sh
# Piper, the voice that says which timer ended (tools/sonos_chime.py --say),
# into ~/.local/share/piper, or $PIPER_DIR.
#
#     sh tools/install_piper.sh
#
# For the Pi's 32-bit Raspberry Pi OS (armv7l). Piper's ready-made program
# wants a newer C library than Debian 10's (2.29 against 2.28), so it gets
# Debian 11's, in its own folder, run through that library's own loader;
# nothing else on the system uses them. Every file is checked against its
# checksum; one already there and right isn't fetched again. It writes
# `speak` (English) and `speak-da` (Danish): text on standard input, a WAV
# to the path it's given. Nothing is played.
set -eu

DIR=${PIPER_DIR:-$HOME/.local/share/piper}
if [ "$(uname -m)" != armv7l ]; then
    echo "install_piper.sh: only the Pi's 32-bit system (armv7l) is set up here, not $(uname -m)" >&2
    exit 1
fi

PIPER=https://github.com/rhasspy/piper/releases/download/2023.11.14-2
GLIBC=http://deb.debian.org/debian/pool/main/g/glibc
GCC=http://deb.debian.org/debian/pool/main/g/gcc-10
VOICE=https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium
VOICE_DA=https://huggingface.co/rhasspy/piper-voices/resolve/main/da/da_DK/talesyntese/medium

mkdir -p "$DIR/downloads"
cd "$DIR/downloads"

# fetch <url> <sha256>: the file, checked, kept under its own name.
fetch() {
    name=${1##*/}
    if [ -f "$name" ] && echo "$2  $name" | sha256sum -c --status; then
        echo "have $name"
        return
    fi
    curl -sSfL -o "$name.part" "$1"
    if ! echo "$2  $name.part" | sha256sum -c --status; then
        rm -f "$name.part"
        echo "install_piper.sh: $name isn't the file expected (its checksum differs)" >&2
        exit 1
    fi
    mv "$name.part" "$name"
    echo "got $name"
}

fetch "$PIPER/piper_linux_armv7l.tar.gz" c6946fcd57c705ed1d4666ea880f80ba0bbbd14de62ecbdd13460baf3bac8e37
fetch "$GLIBC/libc6_2.31-13+deb11u11_armhf.deb" 2b8a57429fd1999ae15c144a09a37a2c37a02ec1c5a5e07eded65455934e3b08
fetch "$GCC/libstdc++6_10.2.1-6_armhf.deb" 879258df2ac36d9733df014c5a5443944e1a5c4ba9a7eebe5dd28547b4ebb541
fetch "$GCC/libgcc-s1_10.2.1-6_armhf.deb" 4cfff89c7f492090c5988298f9f9419d3464d294c43883800a2ed55676581d26
fetch "$VOICE/en_US-lessac-medium.onnx" 5efe09e69902187827af646e1a6e9d269dee769f9877d17b16b1b46eeaaf019f
fetch "$VOICE/en_US-lessac-medium.onnx.json" efe19c417bed055f2d69908248c6ba650fa135bc868b0e6abb3da181dab690a0
fetch "$VOICE_DA/da_DK-talesyntese-medium.onnx" b9271efd25f7b8494bbd28d48dd675c8c119daa284f3ee488008935f515f1241
fetch "$VOICE_DA/da_DK-talesyntese-medium.onnx.json" 89fe13bd251406cc0088570d103ea7ac35823211d8466faf913268ab8506f41b

cd "$DIR"
rm -rf piper sysroot voice voice-da
tar xzf downloads/piper_linux_armv7l.tar.gz
mkdir sysroot voice voice-da
for deb in downloads/*.deb; do
    dpkg-deb -x "$deb" sysroot
done
cp downloads/en_US-lessac-medium.onnx downloads/en_US-lessac-medium.onnx.json voice/
cp downloads/da_DK-talesyntese-medium.onnx downloads/da_DK-talesyntese-medium.onnx.json voice-da/

# wrapper <name> <model>: a speak, Piper with that voice.
wrapper() {
    cat > "$1" <<EOF
#!/bin/sh
# Text on standard input, a WAV to \$1, errors and Piper's notes to standard
# error: Piper, through the C library it was built for (install_piper.sh).
D=\$(dirname "\$0")
L=\$D/sysroot/lib/arm-linux-gnueabihf
exec "\$L/ld-linux-armhf.so.3" --library-path "\$L:\$D/sysroot/usr/lib/arm-linux-gnueabihf:\$D/piper" \\
    "\$D/piper/piper" --model "\$D/$2" \\
    --espeak_data "\$D/piper/espeak-ng-data" --output_file "\$1"
EOF
    chmod 755 "$1"
}
wrapper speak voice/en_US-lessac-medium.onnx
wrapper speak-da voice-da/da_DK-talesyntese-medium.onnx
echo "Piper is in $DIR; try it, silently: echo 'Oven is done.' | $DIR/speak /tmp/oven.wav"
