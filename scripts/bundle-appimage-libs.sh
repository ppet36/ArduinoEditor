#!/usr/bin/env bash
set -euo pipefail

lib_dir="$(realpath "$1")"
llvm_lib_dir="$2"
shift 2

resolve_dependencies() {
    local output
    output="$(LC_ALL=C LD_LIBRARY_PATH="$llvm_lib_dir" ldd "$1")"
    if [[ "$output" == *"not found"* ]]; then
        printf '%s\n%s\n' "Unresolved dependencies for $1" "$output" >&2
        return 1
    fi
    awk '$2 == "=>" && $3 ~ /^\// {print $1, $3}' <<< "$output"
}

copy_library() {
    local name="$1" source="$2"
    if [[ ! -f "$lib_dir/$name" ]]; then
        # Copy under the name used by the loader, even if the source is a symlink.
        cp -L "$source" "$lib_dir/$name"
        chmod u+w "$lib_dir/$name"
        patchelf --set-rpath '$ORIGIN' "$lib_dir/$name"
    fi
}

for executable in "$@"; do
    dependencies="$(resolve_dependencies "$executable")"
    while read -r name source; do
        case "$name" in
            libclang*.so*|libLLVM*.so*|libjpeg.so*|libpng*.so*|libtiff*.so*)
                copy_library "$name" "$source"
                closure="$(resolve_dependencies "$source")"
                while read -r dependency path; do
                    case "$dependency" in
                        ''|libc.so.*|libm.so.*|libmvec.so.*|libdl.so.*|libpthread.so.*|librt.so.*|libresolv.so.*|libutil.so.*|ld-linux*.so.*|libgcc_s.so.*|libstdc++.so.*|libz.so.*)
                            continue ;;
                    esac
                    copy_library "$dependency" "$path"
                done <<< "$closure"
                ;;
        esac
    done <<< "$dependencies"

    patchelf --set-rpath '$ORIGIN/../lib' "$executable"
    output="$(LC_ALL=C env -u LD_LIBRARY_PATH ldd "$executable")"
    if [[ "$output" == *"not found"* ]]; then
        printf '%s\n%s\n' "Unresolved dependencies for staged $executable" "$output" >&2
        exit 1
    fi
done
