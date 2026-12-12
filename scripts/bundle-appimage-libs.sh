#!/usr/bin/env bash
set -euo pipefail

lib_dir="$(realpath "$1")"
build_lib_path="$2"
shift 2

is_bundled_runtime() {
    case "$1" in
        libwx_*.so*|libclang*.so*|libLLVM*.so*|libjpeg.so*|libpng*.so*|libtiff*.so*|libpcre2-32.so*) return 0 ;;
        *) return 1 ;;
    esac
}

resolve_dependencies() {
    local output
    output="$(LC_ALL=C LD_LIBRARY_PATH="$2" ldd "$1")" || return 1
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
    dependencies="$(resolve_dependencies "$executable" "$build_lib_path")"
    while read -r name source; do
        if ! is_bundled_runtime "$name"; then
            continue
        fi
        copy_library "$name" "$source"
        case "$name" in
            libclang*.so*|libLLVM*.so*|libjpeg.so*|libpng*.so*|libtiff*.so*)
                closure="$(resolve_dependencies "$source" "$build_lib_path")"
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
done

for executable in "$@"; do
    dependencies="$(resolve_dependencies "$executable" '')"
    while read -r name source; do
        # A desktop library can load a shared dependency before a bundled
        # library needs it. Require local resolution for the selected runtimes.
        if is_bundled_runtime "$name" &&
            [[ "$(realpath "$source")" != "$lib_dir/$name" ]]; then
            printf '%s\n' "$executable resolves $name outside the AppImage: $source" >&2
            exit 1
        fi
    done <<< "$dependencies"
done
