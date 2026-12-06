#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
jobs=${JOBS:-2}
source_dir="$repo_root/.tools/cross/src"
prefix="$repo_root/.tools/cross/install"
mkdir -p "$source_dir" "$prefix"
cd "$source_dir"

binutils_archive=binutils-2.40.tar.xz
gcc_archive=gcc-12.2.0.tar.xz
curl -fL "https://ftp.gnu.org/gnu/binutils/$binutils_archive" -o "$binutils_archive"
curl -fL "https://ftp.gnu.org/gnu/gcc/gcc-12.2.0/$gcc_archive" -o "$gcc_archive"
printf '%s  %s\n' \
	'a37e042523bc46494d99d5637c3f3d8f9956d9477b748b3b1f6d7dfbb8d968ed52c932e88a4e946c6f77b8f1e1b360ca54c3d298f17193f3b4963472f6925' "$binutils_archive" \
	'e9e857bd81bf7a370307d6848c81b2f5403db8c7b5207f54bce3f3faac3bde63445684092c2bc1a2427cddb6f7746496d9fbbef05fbbd77f2810b2998f1f9173' "$gcc_archive" | sha512sum --check --status

tar -xf "$binutils_archive"
tar -xf "$gcc_archive"
mkdir -p build-binutils build-gcc
cd build-binutils
"$source_dir/binutils-2.40/configure" --target=x86_64-elf --prefix="$prefix" \
	--with-sysroot --disable-nls --disable-werror
make -j"$jobs"
make install
cd ../build-gcc

"$source_dir/gcc-12.2.0/configure" --target=x86_64-elf --prefix="$prefix" \
	--disable-nls --enable-languages=c,c++ --without-headers --disable-shared \
	--disable-multilib --disable-hosted-libstdcxx \
	--disable-threads --disable-libssp --disable-libquadmath --disable-libgomp \
	--disable-libatomic
make -j"$jobs" all-gcc all-target-libgcc
make install-gcc install-target-libgcc

if [[ -n "${GITHUB_PATH:-}" ]]; then
	printf '%s\n' "$prefix/bin" >>"$GITHUB_PATH"
fi
