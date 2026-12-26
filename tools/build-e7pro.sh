#!/usr/bin/env bash
# Build all HyperApps native artifacts for the Youdao Earing E7 Pro.
#
#   target: armv7 EABI5 hard-float / uClibc-ng 1.0.43 / Rockchip RV1106G (single Cortex-A7)
#
# Why a separate script: the repo's existing builds use `zig cc -target arm-linux-gnueabihf.*`,
# i.e. glibc. Zig 0.17 has no uClibc target at all (`zig targets` lists only musl/none/wasi),
# and the E7 Pro rootfs has /lib/ld-uClibc.so.0 but no libc.so.6 — every glibc artifact in
# libs/ is unloadable there. So this script uses a Bootlin prebuilt uClibc-ng toolchain and
# builds player.c with PLAYER_DEVICE=1 (16bpp RGB565 single-buffer fb0 + ffmpeg ALSA output).
#
# Produces 7 artifacts: 2 standalone binaries + 5 JSAPI shared libraries (http, local_ops,
# file_ext_epub, player, fs). fs_plugin.c is the ES module "fs" provider; the previous
# prebuilt libjsapi_fs.so was a glibc build and has been replaced by this uClibc one.
#
# Usage:
#   bash tools/build-e7pro.sh                 # download toolchain if needed, build, install into libs/
#   TOOLCHAIN_DIR=/path/to/toolchain bash tools/build-e7pro.sh   # use a pre-provisioned toolchain
#
# Artifacts are written to libs/ root on purpose: the Falcon runtime only loads libs/*.so
# (sub-directories like libs/arm64/ are picked up by our own controller for standalone
# binaries, not by the JSAPI loader). This branch targets E7 Pro exclusively.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
INC="$ROOT/native"
OUT="$ROOT/native/dist-e7pro"
LIBS="$ROOT/libs"

# Bootlin aarch32 uClibc-ng, eabihf. Pinned: bump deliberately, the C-library ABI
# (ld-uClibc.so.0/.1) is what decides whether the device can load the result.
BOOTLIN_BASE="https://toolchains.bootlin.com/downloads/releases/toolchains/armv7-eabihf/tarballs"
TOOLCHAIN_NAME="${TOOLCHAIN_NAME:-armv7-eabihf--uclibc--stable-2024.05-1}"
TOOLCHAIN_TARBALL="$TOOLCHAIN_NAME.tar.xz"
TOOLCHAIN_URL="$BOOTLIN_BASE/$TOOLCHAIN_TARBALL"
TOOLCHAIN_SHA_URL="$BOOTLIN_BASE/$TOOLCHAIN_NAME.sha256"
CACHE_DIR="${CACHE_DIR:-$ROOT/.toolchain-cache}"
TC_ROOT="${TOOLCHAIN_DIR:-$CACHE_DIR/$TOOLCHAIN_NAME}"

rm -rf "$OUT"
mkdir -p "$OUT" "$LIBS"

# ---------------------------------------------------------------- toolchain
find_gcc() {
  # Bootlin renames the tuple across releases (arm-buildroot-linux-uclibcgnueabihf,
  # arm-linux-uclibcgnueabihf, ...). SDK packages may also nest bin/ or expose gcc
  # as a symlink, so search the extracted SDK rather than assuming a flat bin/.
  local gcc
  gcc="$(find "$TC_ROOT" \( -type f -o -type l \) -name '*-gcc' -print 2>/dev/null | head -1 || true)"
  printf '%s' "$gcc"
}

if [ -z "$(find_gcc)" ]; then
  echo "== fetching $TOOLCHAIN_TARBALL =="
  mkdir -p "$CACHE_DIR"
  if [ ! -f "$CACHE_DIR/$TOOLCHAIN_TARBALL" ]; then
    curl -fL --retry 3 -o "$CACHE_DIR/$TOOLCHAIN_TARBALL" "$TOOLCHAIN_URL"
  fi
  # Verify before extracting: a truncated archive silently produces a half toolchain.
  if curl -fsSL --retry 3 -o "$CACHE_DIR/$TOOLCHAIN_NAME.sha256" "$TOOLCHAIN_SHA_URL"; then
    ( cd "$CACHE_DIR" && sha256sum -c "$TOOLCHAIN_NAME.sha256" )
  else
    echo "warning: no .sha256 available for $TOOLCHAIN_NAME, continuing unverified" >&2
  fi
  mkdir -p "$TC_ROOT"
  tar -xf "$CACHE_DIR/$TOOLCHAIN_TARBALL" -C "$TC_ROOT" --strip-components=1
fi

GCC="$(find_gcc)"
[ -n "$GCC" ] || {
  echo "no executable *-gcc found under $TC_ROOT" >&2
  find "$TC_ROOT" -maxdepth 5 \( -type f -o -type l \) -name '*gcc*' -print >&2 || true
  exit 1
}
[ -x "$GCC" ] || { echo "compiler is not executable: $GCC" >&2; exit 1; }
CC=("$GCC" -march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard -mthumb)
echo "== toolchain: $GCC =="
"${CC[@]}" --version | head -1

# ---------------------------------------------------------------- builds
echo "== [1/7] standalone HTTP daemon =="
"${CC[@]}" -O2 -g0 -fno-ident -ffile-prefix-map="$ROOT"=. -static-libgcc \
  -I "$INC" \
  "$ROOT/native/http_server.c" "$ROOT/native/device_discovery.c" "$ROOT/native/web_shell.c" "$ROOT/native/file_manager.c" \
  "$ROOT/native/app_manager.c" "$ROOT/native/amr_info.c" "$ROOT/native/amr_update.c" \
  "$ROOT/native/httpd_main.c" \
  -lpthread -o "$OUT/hyperfile-httpd"

echo "== [2/7] standalone self-updater =="
"${CC[@]}" -O2 -g0 -fno-ident -ffile-prefix-map="$ROOT"=. -static-libgcc \
  -I "$INC" "$ROOT/native/updater_main.c" -o "$OUT/hyperfile-updater"

echo "== [3/7] QuickJS process controller plugin =="
# peer_transfer.c runs the device-to-device transfer client inside this plugin
# (the Falcon host has no fetch/XHR); file_manager.c confines every peer path
# to the shared root. pthread is needed for the transfer worker thread.
"${CC[@]}" -shared -fPIC -O2 -g0 -fvisibility=hidden -ffile-prefix-map="$ROOT"=. \
  -static-libgcc -I "$INC" \
  "$ROOT/native/http_controller_plugin.c" "$ROOT/native/peer_transfer.c" \
  "$ROOT/native/file_manager.c" -ldl -lpthread \
  -o "$OUT/libjsapi_hyperfile_http.so"

echo "== [4/7] local operations JSAPI =="
"${CC[@]}" -shared -fPIC -O2 -g0 -fvisibility=hidden -ffile-prefix-map="$ROOT"=. \
  -static-libgcc -I "$INC" \
  "$ROOT/native/local_ops_plugin.c" "$ROOT/native/app_manager.c" \
  "$ROOT/native/amr_info.c" "$ROOT/native/amr_update.c" \
  -o "$OUT/libjsapi_hyperfile_local_ops.so"

echo "== [5/7] EPUB file extension JSAPI =="
"${CC[@]}" -shared -fPIC -O2 -g0 -fvisibility=hidden -ffile-prefix-map="$ROOT"=. \
  -static-libgcc -I "$INC" -I "$INC/third_party" \
  "$ROOT/native/epub_plugin.c" "$ROOT/native/epub_parser.c" \
  "$ROOT/native/third_party/miniz.c" "$ROOT/native/third_party/miniz_tdef.c" \
  "$ROOT/native/third_party/miniz_tinfl.c" \
  -pthread -o "$OUT/libjsapi_hyperfile_file_ext_epub.so"

echo "== [6/7] video player JSAPI (PLAYER_DEVICE=1) =="
# The one place where the device profile actually changes behaviour: fb depth,
# blit stride, filter chain pixel format, decoder threads, audio backend.
"${CC[@]}" -shared -fPIC -O2 -g0 -fvisibility=hidden -ffile-prefix-map="$ROOT"=. \
  -static-libgcc -DPLAYER_DEVICE=1 -I "$INC" "$ROOT/native/player.c" -lpthread \
  -Wl,-soname,libjsapi_player.so -o "$OUT/libjsapi_player.so"

echo "== [7/7] fs JSAPI =="
"${CC[@]}" -shared -fPIC -O2 -g0 -fvisibility=hidden -ffile-prefix-map="$ROOT"=. \
  -static-libgcc -I "$INC" "$ROOT/native/fs_plugin.c" \
  -Wl,-soname,libjsapi_fs.so -o "$OUT/libjsapi_fs.so"

# ---------------------------------------------------------------- self-check
# Three things must hold or the device rejects the binary at dlopen() time:
#   1. EM_ARM with EF_ARM_ABI_FLOAT_HARD (e_flags 0x05000400) — the kernel refuses
#      soft-float objects against this hard-float rootfs.
#   2. NEEDED libc.so.0 and NOT libc.so.6 — uClibc soname vs glibc soname.
#   3. custom_init_jsapis exported — the Falcon JSAPI entry point.
echo "== ELF checks =="
SO_FILES=(
  "$OUT/libjsapi_hyperfile_http.so"
  "$OUT/libjsapi_hyperfile_local_ops.so"
  "$OUT/libjsapi_hyperfile_file_ext_epub.so"
  "$OUT/libjsapi_player.so"
  "$OUT/libjsapi_fs.so"
)
BIN_FILES=(
  "$OUT/hyperfile-httpd"
  "$OUT/hyperfile-updater"
)
fail=0
check_common() {
  local f="$1" is_so="$2"
  local machine
  machine="$("${GCC%-gcc}-readelf" -h "$f" | awk '/Machine:/ {print $NF}')"
  if [ "$machine" != "ARM" ]; then
    echo "FAIL $f: Machine=$machine (want ARM)"; fail=1; return
  fi
  if ! "${GCC%-gcc}-readelf" -A "$f" | grep -q 'Tag_ABI_VFP_args: VFP registers'; then
    echo "FAIL $f: not ARM hard-float"; fail=1; return
  fi
  local needed
  needed="$("${GCC%-gcc}-readelf" -d "$f" | grep NEEDED | sed 's/.*\[//;s/\]//' | tr '\n' ' ')"
  case " $needed" in
    *" libc.so.6 "*|*" ld-linux"* ) echo "FAIL $f: glibc dependency in [$needed]"; fail=1; return ;;
  esac
  if [ "$is_so" = so ]; then
    if ! "${GCC%-gcc}-readelf" -d "$f" | grep -q 'NEEDED.*libc.so.0'; then
      echo "note: $f has no explicit libc.so.0 NEEDED ([$needed])"
    fi
    if ! "${GCC%-gcc}-nm" -D "$f" | grep -q ' T custom_init_jsapis'; then
      echo "FAIL $f: custom_init_jsapis not exported"; fail=1; return
    fi
  fi
  # The device rootfs libc.so.0 is a minimal uClibc build that does NOT export the
  # newlib/glibc style ctype accessors, nor __register_frame_info. The Bootlin
  # toolchain compiles <ctype.h> macros into __ctype_b_loc/__ctype_tolower_loc, so a
  # single isdigit()/isspace() call makes the whole dlopen() fail on device with
  # "could not load module filename '<name>'". Use native/hf_ascii.h instead.
  local badsyms
  badsyms="$("${GCC%-gcc}-nm" -D "$f" 2>/dev/null | awk '$1 == "U" && $2 ~ /^(__ctype_b_loc|__ctype_tolower_loc|__ctype_toupper_loc)$/ {print $2}' | tr '\n' ' ')"
  if [ -n "$badsyms" ]; then
    echo "FAIL $f: unresolved symbols not present in device libc.so.0: [$badsyms]"; fail=1; return
  fi
  echo "OK   $(basename "$f"): ARM hard-float, NEEDED=[$needed]"
}
for f in "${SO_FILES[@]}"; do check_common "$f" so; done
for f in "${BIN_FILES[@]}"; do check_common "$f" bin; done
[ "$fail" = 0 ] || { echo "ELF self-check failed"; exit 1; }

# ---------------------------------------------------------------- install
cp "$OUT/libjsapi_hyperfile_http.so"        "$LIBS/libjsapi_hyperfile_http.so"
cp "$OUT/libjsapi_hyperfile_local_ops.so"   "$LIBS/libjsapi_hyperfile_local_ops.so"
cp "$OUT/libjsapi_hyperfile_file_ext_epub.so" "$LIBS/libjsapi_hyperfile_file_ext_epub.so"
cp "$OUT/libjsapi_player.so"                "$LIBS/libjsapi_player.so"
cp "$OUT/libjsapi_fs.so"                    "$LIBS/libjsapi_fs.so"
cp "$OUT/hyperfile-httpd"                   "$LIBS/libhyperfile-httpd.so"
cp "$OUT/hyperfile-updater"                 "$LIBS/libhyperfile-updater.so"
chmod 755 "$LIBS/libhyperfile-httpd.so" "$LIBS/libhyperfile-updater.so"
echo "== installed into libs/ (E7 Pro / uClibc-ng build) =="
echo "libs/libjsapi_fs.so is built from native/fs_plugin.c with the uClibc-ng toolchain and"
echo "provides the ES module 'fs' (readdir/stat/exists/mkdir/rm/unlink/readFile/writeFile)."
