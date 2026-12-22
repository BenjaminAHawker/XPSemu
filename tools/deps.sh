#!/usr/bin/env bash
# hakuX's third-party sources at the revisions android/README.md names, in
# ~/ps5/xog/deps (NC_DEPS). Prints that table first.
set -u
core=$HOME/ps5/xog/core
deps=$HOME/ps5/xog/deps
mkdir -p "$deps"
sed -n 27,42p "$core/android/README.md" | cut -c1-110
get() {  # name url tag-or-commit
  [ -e "$deps/$1/.done" ] && { echo "have $1"; return; }
  rm -rf "${deps:?}/$1"
  if [[ $3 =~ ^[0-9a-f]{40}$ ]]; then     # a commit: clone --branch takes only names
    git init -q "$deps/$1" && git -C "$deps/$1" fetch -q --depth 1 "$2" "$3" 2>/dev/null &&
      git -C "$deps/$1" checkout -q --detach FETCH_HEAD
  else
    git clone -q --depth 1 --branch "$3" "$2" "$deps/$1" 2>/dev/null
  fi
  if [ $? -eq 0 ]; then
    touch "$deps/$1/.done"
    echo "got  $1 $3"
  else
    echo "FAIL $1 $3"
  fi
}
get volk https://github.com/zeux/volk.git 1.4.304
get glslang https://github.com/KhronosGroup/glslang.git 16.1.0
get vma https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git v3.3.0
get libslirp https://gitlab.freedesktop.org/slirp/libslirp.git v4.7.0
get spirv_reflect https://github.com/KhronosGroup/SPIRV-Reflect.git add6af02277f4dbe88319e90612cdc1721bf9815
get libchdr https://github.com/rtissera/libchdr.git 47d794151b2b64f6aba60304e6480f4f5a2bc24b    # CHD images (BSD-3-Clause); later ones have avhuff in unity.c too
mkdir -p "$deps/root/subprojects"
get root/subprojects/nv2a_vsh_cpu https://github.com/abaire/nv2a_vsh_cpu.git 1ae9f75548407cc4aa58f94f67c908fa6e917cc9
ls "$deps" "$deps/root/subprojects/nv2a_vsh_cpu/src" | head -40
du -sh "$deps"
