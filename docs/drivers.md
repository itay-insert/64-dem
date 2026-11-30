# Kernel driver reference

- [USB host controllers, HID keyboards, and mass storage](usb.md)
- [USB asynchronous packet API](usb-async.md)
- [NVMe storage](nvme.md)

## Start a diagnosis

Run `./run-qemu.sh --no-gcc` for the UEFI guest or
`./bios_qemu.sh --no-gcc` for the BIOS guest. QEMU's terminal receives
kernel debug output from port `0xe9`. USB HID diagnostics go there even
when the guest framebuffer shows no message. Use the guest's `disksts`
command to see registered drives, initialization status, and native
geometry. Record the boot mode, PCI address, controller type, and the
last successful stage when comparing runs.

The [device registry](../boot/kernel/drivers/devices.cpp) tracks devices
and I/O mappings. The [PCI layer](../boot/kernel/drivers/pci/pci.c) supplies
enumeration, BAR access, and command-register setup. The
[PCI IRQ code](../boot/kernel/drivers/pci/irq.c) handles MSI/MSI-X setup.
If PCI discovery succeeds but I/O fails, distinguish resource mapping,
bus mastering, interrupt delivery, and completion processing.

## Other drivers

| Driver | Entry points and first checks |
| --- | --- |
| PS/2 keyboard | [`ps2.cpp`](../boot/kernel/drivers/keyboard/ps2.cpp) initializes the i8042 and feeds decoded input into the shared keyboard queues. Check the first-port clock, Set 1 translation, and IOAPIC keyboard route. If bytes arrive but keys decode incorrectly, inspect prefixes and make/break bytes before queue delivery. |
| ATA / IDE | [`ide.cpp`](../boot/kernel/drivers/storage/ide/ide.cpp) supplies the disk adapter. [ATA commands](../boot/kernel/drivers/storage/ide/ata.c) and [IDENTIFY decoding](../boot/kernel/drivers/storage/ide/ataid.c) are separate. Check channel and drive selection, the raw IDENTIFY response, and BUSY/DRQ/ERR status before checking the partition. |
| SATA / AHCI | [`sata.cpp`](../boot/kernel/drivers/storage/ide/sata.cpp) supplies the controller and disk adapter. Check the AHCI BAR, implemented port and link state, command-list and receive-FIS DMA, then the port error and command completion state. Use the registered drive through the same sector interface as ATA. |
| PC speaker | [`spkr.cpp`](../boot/kernel/drivers/spkr.cpp) wraps the [PIT and speaker port code](../boot/kernel/drivers/pcspkr.c). Try `beep 440 200` in the guest. Check PIT channel 2, port `0x61`, and the QEMU audio backend. The headless UEFI launcher uses the silent backend. |
| PM timer and HPET | [`timer.cpp`](../boot/kernel/drivers/timers/timer.cpp) selects a timer source. Compare the reported signature, frequency, and a pair of counter readings. The [PM timer](../boot/kernel/drivers/timers/pm.cpp) uses the FADT timer resource. [HPET](../boot/kernel/drivers/timers/hpet.cpp) uses a mapped register block. Deadline code needs to account for the effective counter width. |
| LAPIC timer and RTC | [`lapic.cpp`](../boot/kernel/drivers/timers/lapic.cpp) calibrates the local timer against the selected timer source. Check the source first if calibration fails, then the local APIC timer vector and delivery. For wrong wall-clock time, check [`rtc.c`](../boot/kernel/drivers/timers/rtc.c), CMOS update status, and format conversion. |
| ACPI power management | [`acpiPM.cpp`](../boot/kernel/drivers/acpiPM.cpp) implements the shell's `shutdown` and `reboot` paths. Check the FADT register addresses, reset value, and the discovered sleep type for shutdown. |
| Framebuffer console | [`vga.c`](../boot/kernel/drivers/display/vga.c) draws into a back buffer and presents modified regions to the boot framebuffer. For missing pixels, check framebuffer address, pitch, pixel format, and presentation. For user framebuffers, also check render ownership and the result of `set_fb`. |

Drivers that expose disks use the [storage registry](../boot/kernel/drivers/storage/storage.cpp).
The device table and the storage registry are separate. A controller can be
visible in PCI or mapped for I/O without producing an initialized disk.
