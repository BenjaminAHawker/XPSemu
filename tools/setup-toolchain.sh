#!/usr/bin/env bash
# Sets up everything tools/build.sh needs in ~/ps5, at pinned revisions:
#
#   ~/ps5/xemu                       this checkout (a link)
#   ~/ps5/xog/core, xog-writefix/core  its core/ (links)
#   ~/ps5/PS5_Vulkan                 the payload SDK, libc.prx and RADV
#   ~/ps5/xog/deps                   third-party sources (tools/deps.sh)
#   ~/ps5/xog/tool/ps5-native-tool   the ELF to eboot.bin converter, patched for XPSemu's load address
#   ps5/deps/prefix                  zlib, mbedTLS, curl and SDL3 for the PS5
#
# x86_64 Ubuntu 24.04 (the develop release's CI runs the same script). Packages:
#   sudo apt-get install -y $(tools/setup-toolchain.sh --packages)
#
# What's already there is kept, so a second run is quick. --slim then removes what only
# building the toolchain needs (sources, object files), to keep CI's cache small.
set -euo pipefail

packages="clang-18 lld-18 lld llvm-18 llvm-18-dev libclang-18-dev libclang-cpp18-dev libclang-rt-18-dev
libclc-18-dev libllvmspirvlib-18-dev spirv-tools glslang-tools python3-venv rsync cmake ninja-build bison flex
autoconf automake libtool pkgconf wget unzip zip xz-utils bzip2"

ps5_vulkan_rev=7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc
payload_sdk_rev=b83202be73e930050e00de0f1b4d9ec46c0391bf    # PS5_Vulkan tools/setup-native-dependencies.sh
mesa_rev=1ba9874f478657ccf6da72ce55f0260164cc0bd0           # PS5_Vulkan tools/build-radv.sh

slim=
case "${1:-}" in
  --packages) echo $packages; exit 0 ;;
  --slim) slim=1 ;;
  "") ;;
  *) echo "usage: tools/setup-toolchain.sh [--packages | --slim]" >&2; exit 2 ;;
esac

B=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
P=$HOME/ps5
vk=$P/PS5_Vulkan
step() { echo "==> $*"; }

link() {  # target path
  if [ -e "$2" ] && [ ! -L "$2" ]; then
    [ "$(readlink -f "$2")" = "$(readlink -f "$1")" ] && return
    echo "$2 is there already and isn't a link to $1" >&2; exit 1
  fi
  mkdir -p "$(dirname "$2")"
  ln -sfn "$1" "$2"
}

clone() {  # name revision: a mihawk-99 repository's one commit
  [ "$(cat "$P/$1/.xpsemu-rev" 2>/dev/null)" = "$2" ] && return
  [ -d "$P/$1/.git" ] || git init -q "$P/$1"
  git -C "$P/$1" fetch -q --depth 1 "https://github.com/mihawk-99/$1.git" "$2"
  git -C "$P/$1" checkout -q --detach FETCH_HEAD
  echo "$2" > "$P/$1/.xpsemu-rev"
}

download() {  # url sha256 file
  [ -f "$3" ] && echo "$2  $3" | sha256sum --check --status && return
  mkdir -p "$(dirname "$3")"
  curl -fsSL --retry 3 -o "$3.part" "$1"
  echo "$2  $3.part" | sha256sum --check --status || { echo "$1: not the file expected" >&2; exit 1; }
  mv "$3.part" "$3"
}

step "layout in $P"
link "$B" "$P/xemu"
link "$B/core" "$P/xog/core"
link "$B/core" "$P/xog-writefix/core"

step "meson"
if [ ! -x "$P/venv/bin/meson" ]; then     # Ubuntu's own is too old for Mesa
  python3 -m venv "$P/venv"
  "$P/venv/bin/pip" install -q meson==1.9.1 mako==1.3.10 ply==3.11 pyyaml==6.0.3 packaging==25.0 \
    jsonschema==4.25.1 jinja2==3.1.6    # these two: mbedTLS
fi
export PATH="$P/venv/bin:$PATH"

step "PS5_Vulkan: payload SDK, libc.prx"
clone PS5_Vulkan "$ps5_vulkan_rev"
if [ ! -f "$vk/runtime/libc.prx" ]; then
  clone PS5_PayloadSDK "$payload_sdk_rev"
  # From GitHub: zlib.net is often down. PS5_Vulkan checks its hash itself.
  download https://github.com/madler/zlib/releases/download/v1.3.2/zlib-1.3.2.tar.gz \
    bb329a0a2cd0274d05519d61c667c062e06990d72e125ee2dfa8de64f0119d16 "$vk/.deps/native/zlib/zlib-1.3.2.tar.gz"
  bash "$vk/tools/setup-native-dependencies.sh"
  make -C "$vk" libc
fi

step "RADV (about 10 minutes the first time)"
if [ ! -f "$vk/.deps/native/radv-release/PROVENANCE.txt" ]; then
  clone PS5_Mesa "$mesa_rev"
  cache=$vk/.deps/work/radv-src/subprojects/packagecache
  wrap=https://github.com/mesonbuild/wrapdb/releases/download/zlib_1.3.1-1
  download $wrap/zlib-1.3.1.tar.gz \
    9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23 "$cache/zlib-1.3.1.tar.gz"
  download $wrap/zlib_1.3.1-1_patch.zip \
    e79b98eb24a75392009cec6f99ca5cdca9881ff20bfa174e8b8926d5c7a47095 "$cache/zlib_1.3.1-1_patch.zip"
  bash "$vk/tools/build-radv.sh" release
fi

step "converter"
if [ ! -x "$P/xog/tool/ps5-native-tool" ] || [ "$B/tools/ps5-native-tool-text-base.diff" -nt "$P/xog/tool/ps5-native-tool" ]; then
  # Patched in a copy: PS5_Vulkan's own tree stays as it is
  work=$(mktemp -d)
  mkdir -p "$work/tooling" "$P/xog/tool"
  cp -r "$vk/tooling/native" "$work/tooling/"
  patch -d "$work" -p1 < "$B/tools/ps5-native-tool-text-base.diff"
  z=$vk/.deps/native/zlib/root/usr
  clang++-18 -std=c++20 -O2 -I "$z/include" \
    "$work"/tooling/native/{native_app_builder,self_container,elf_object,sce_module_writer}.cpp \
    "$z/lib/libz.a" -o "$P/xog/tool/ps5-native-tool"
  rm -rf "$work"
fi

step "third-party sources"
deps=$P/xog/deps
if [ ! -e "$deps/libslirp/.done" ]; then    # Ubuntu's copy of the 4.7.0 release: deps.sh then has it
  download http://archive.ubuntu.com/ubuntu/pool/main/libs/libslirp/libslirp_4.7.0.orig.tar.bz2 \
    358ce8b6ea59ec9deac937cc754f0115b992839e7b0cddf30ffb8f77dc21da82 "$P/downloads/libslirp-4.7.0.tar.bz2"
  rm -rf "$deps/libslirp"; mkdir -p "$deps/libslirp"
  tar -xjf "$P/downloads/libslirp-4.7.0.tar.bz2" -C "$deps/libslirp" --strip-components=1
  touch "$deps/libslirp/.done"
fi
bash "$B/tools/deps.sh" > "$P/deps.log" 2>&1 || true
grep -E '^(got|FAIL) ' "$P/deps.log" || true
for d in volk glslang vma libslirp spirv_reflect libchdr root/subprojects/nv2a_vsh_cpu; do
  [ -e "$deps/$d/.done" ] || { echo "tools/deps.sh couldn't get $d" >&2; exit 1; }
done
[ -f "$B/subprojects/imgui/imgui.cpp" ] || (cd "$B" && meson subprojects download imgui)

step "PS5 libraries"
src=$B/ps5/deps/src
if [ ! -f "$B/ps5/deps/prefix/lib/libz.a" ] && [ ! -d "$src/zlib-1.3.1" ]; then
  download https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz \
    9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23 "$P/downloads/zlib-1.3.1.tar.gz"
  mkdir -p "$src"; tar -xzf "$P/downloads/zlib-1.3.1.tar.gz" -C "$src"
fi
if [ ! -f "$B/ps5/deps/prefix/lib/libcurl.a" ] && [ ! -d "$src/curl-8.16.0" ]; then
  download https://github.com/curl/curl/releases/download/curl-8_16_0/curl-8.16.0.tar.xz \
    40c8cddbcb6cc6251c03dea423a472a6cea4037be654ba5cf5dec6eb2d22ff1d "$P/downloads/curl-8.16.0.tar.xz"
  mkdir -p "$src"; tar -xJf "$P/downloads/curl-8.16.0.tar.xz" -C "$src"
fi
bash "$B/ps5/deps/build-deps.sh" compat zlib mbedtls curl sdl3 > "$P/build-deps.log" 2>&1 ||
  { tail -40 "$P/build-deps.log" >&2; exit 1; }
for l in z mbedtls mbedx509 mbedcrypto curl SDL3; do
  [ -f "$B/ps5/deps/prefix/lib/lib$l.a" ] || { echo "ps5/deps/build-deps.sh didn't build lib$l" >&2; exit 1; }
done

if [ -n "$slim" ]; then
  step "removing what only the setup needs"
  rm -rf "$vk/.deps/work" "$vk/.git" "$P/PS5_PayloadSDK" "$P/downloads" "$src"
  # build.sh takes Mesa's headers only
  [ ! -d "$P/PS5_Mesa" ] || find "$P/PS5_Mesa" -mindepth 1 -maxdepth 1 ! -name include ! -name .xpsemu-rev -exec rm -rf {} +
fi
step "ready: tools/build.sh"
