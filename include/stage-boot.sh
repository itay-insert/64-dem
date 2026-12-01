# Stage the runtime files shared by the BIOS and UEFI boot paths.
stage_boot_files() {
    local source_dir="$1" destination_dir="$2" bootloader="$3"

    mkdir -p -- "$destination_dir/boot" "$destination_dir/EFI/BOOT" &&
        cp -- "$source_dir"/boot/{stage2.bin,stage3.bin,stage4.elf,kernel.elf} \
            "$destination_dir/boot/" &&
        cp -- "$bootloader" "$destination_dir/EFI/BOOT/BOOTX64.EFI"
}
