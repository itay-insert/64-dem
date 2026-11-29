# Stage the guest shell without the host-side toolchain source trees.
stage_shell_without_toolchain() (
    shopt -s dotglob nullglob
    local source_dir="$1" destination_dir="$2" entry
    local -a entries=()

    mkdir -- "$destination_dir"
    for entry in "$source_dir"/*; do
        case "${entry##*/}" in
            gcc|binutils-gdb) continue ;;
        esac
        entries+=("$entry")
    done
    if ((${#entries[@]})); then
        cp -R -- "${entries[@]}" "$destination_dir/"
    fi
)
