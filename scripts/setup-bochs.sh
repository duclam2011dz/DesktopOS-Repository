#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
SOURCE="$ROOT/.tools/bochs-source"
PREFIX="$ROOT/.tools/bochs-build/stable"
TAG=REL_3_1_FINAL

if [[ ! -d "$SOURCE/.git" ]]; then
	mkdir -p "$ROOT/.tools"
	git clone --depth 1 --branch "$TAG" https://github.com/bochs-emu/Bochs.git "$SOURCE"
else
	git -C "$SOURCE" fetch --depth 1 origin "refs/tags/$TAG:refs/tags/$TAG"
	git -C "$SOURCE" checkout --detach "$TAG"
fi

cd "$SOURCE"
./configure \
	--prefix="$PREFIX" \
	--enable-x86-64 \
	--enable-debugger \
	--with-term \
	--with-nogui
make -j"${JOBS:-$(nproc)}"
make install

"$PREFIX/bin/bochs" --help cpu | grep -q corei7_sandy_bridge_2600k
echo "Bochs x86-64 debugger installed in $PREFIX"
