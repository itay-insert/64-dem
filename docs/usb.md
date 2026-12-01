# USB host controllers, HID keyboards, and mass storage

See the [driver index](drivers.md) for shared diagnostics and the
[asynchronous packet API](usb-async.md) for request ownership and controller limits.

## From PCI to an endpoint

[`GlobalUSB`](../boot/kernel/drivers/usb/usb.cpp) discovers UHCI, OHCI, EHCI,
and xHCI host controllers. Their implementations own the registers, DMA
descriptors or rings, and root-port state. The shared enumeration path resets
a port, gets descriptors, assigns an address, and configures the device and
its endpoints. Class drivers consume the resulting interface and endpoint
records.

An endpoint handle is relative to one controller object. It packs the **port
array index** in bits 16–23, **interface array index** in bits 8–15, and
**endpoint array index** in bits 0–7. A physical port number, USB device address,
descriptor interface number, and endpoint address such as `0x81` are distinct
values. Log the controller identity and both the handle and descriptor address
when tracing a transfer.

| Interface | Use |
| --- | --- |
| `usb_send_packet` | Synchronous endpoint-zero control requests such as SET_PROTOCOL. |
| `usb_transfer` | Foreground blocking bulk or interrupt packet, bounded by the endpoint's maximum packet size. |
| `usb_submit_transfer`, `usb_read_transfer`, `usb_cancel_transfer` | Foreground asynchronous packet I/O. Keep the controller and request ID together and collect the terminal result. |
| `usb_register_interrupt` | Recurring interrupt-IN subscription used by HID. The completion callback should do bounded work. |

The IRQ and timer service paths progress the same controller state. A missing
hardware interrupt can coexist with working I/O through polling. During a
blocking bulk call, the wrapper also progresses the keyboard subscription.
See [USB IRQ handling](../boot/kernel/drivers/usb/usb_irq.cpp) and
[background service](../boot/kernel/drivers/usb/usb_background.cpp).

## Downstream hubs

Boot enumeration scans configured hubs after the root ports. It powers the
downstream ports, waits for stable connections, resets connected devices,
and uses the reported speed to configure each child. Hub ports are bounded
by the controller's device handle capacity and the USB topology depth.
UHCI and OHCI address full- and low-speed children directly. EHCI uses a
high-speed hub's transaction translator for full-speed bulk and full- or
low-speed interrupt IN. xHCI records the route, translator, and root port
in the slot context.

The power, status, and reset sequence follows the USB hub class requests
used by [TinyUSB](https://github.com/hathach/tinyusb/blob/master/src/host/hub.c)
and [Linux](https://github.com/torvalds/linux/blob/master/drivers/usb/core/hub.c).
Linux also handles runtime hub change notifications, broader reset recovery,
and additional controller quirks. The current downstream scan runs at boot.

The QEMU concurrency probe can put a boot keyboard and a Bulk-Only SCSI
disk behind two full-speed hubs with `--nested-hubs` on xHCI, OHCI, or UHCI.
It checks drive initialization, a WRITE(10)/READ(10) round trip, and keyboard
reports during patterned sector reads. Use `--hub-failure` to test direct
devices while a hub class request stalls. QEMU's full-speed hub model leaves
EHCI split transactions and SuperSpeed hubs to hardware verification.

## HID keyboard

Use `read_key(true, false)` for nonblocking character input or
`read_key(false, false)` for nonblocking PC Set 1 scancodes. The second
argument requests a wait when true. PS/2 and USB feed the same
[`GlobalKeyboard`](../boot/kernel/drivers/keyboard/keyboard.cpp) queues.
USB HID usage `0x29` becomes Escape scancode `0x01` on press,
`0x81` on release, and character `0x1b` on press.

1. Look for `HID keyboard found` and then `selected keyboard port` in the QEMU
   debug stream. The first identifies a matching interface. The second confirms
   a selected interrupt-IN endpoint on a configured device. The class,
   subclass, and protocol are `03/01/01`.
2. Follow [`HIDK::init`](../boot/kernel/drivers/keyboard/hid.cpp) through
   SET_PROTOCOL(0) and interrupt subscription. Its messages report failure
   reasons and whether the subscription starts with MSI/MSI-X or polling.
3. Check [`HIDK::completion`](../boot/kernel/drivers/keyboard/hid.cpp) for
   status, hardware status, actual length, and handle. An idle keyboard
   normally leaves its interrupt-IN request pending. A valid boot report has
   eight bytes. If reports arrive but the shell gets no keys, trace
   [report decoding](../boot/kernel/drivers/keyboard/hid_report.cpp) and the
   matching character or scancode queue.
4. For disconnect/reconnect failures, follow the port-change flag through
   foreground hotplug service, request retirement, device re-enumeration, and
   resubscription. The debug stream reports removal and whether the reattached
   keyboard is ready. A callback failure clears held keys and marks the port
   for foreground service.

## USB mass storage (UMS)

[`ums_discover`](../boot/kernel/drivers/storage/ums.cpp) selects SCSI
Transparent Bulk-Only Transport interfaces (`08/06/50`) with bulk IN and
OUT endpoints. Discovery populates the storage registry at initialization.
The implementation uses LUN 0. Keyboard hotplug service does not register
new UMS drives.

From the guest shell, run `disksts` and look for an initialized `UMS` drive.
Kernel callers use the registered [`disk_drive`](../boot/kernel/include/drivers/storage/storage.hpp)
and its `read_sectors(lba, count, buffer)` or `write_sectors(lba, count, buffer)`
methods. Both take 512-byte units, so allocate `count * 512` bytes. The
reported `sector_size` and `block_count` describe native device geometry.
The adapter translates requests to native blocks and reads existing blocks
before partial-block writes. The public methods return void.

| Where it stops | What to inspect |
| --- | --- |
| No UMS drive | Check device configuration, the `08/06/50` tuple, and both bulk endpoint records. A USB disk using UAS needs a BOT interface for this driver. |
| `inquiry failed` or `test unit ready failed` | Check controller completion status and follow REQUEST SENSE for media readiness. |
| `READ CAPACITY(10) failed` | Check the returned capacity bytes and command status before debugging filesystem code. |
| Listed drive, failed read or write | Trace `ums_command` through the CBW on bulk OUT, optional data phase, and CSW on bulk IN. Record the CDB opcode, tag, packet lengths, CSW signature, status, residue, and actual data length. |
| Data transfer stalls when HID is present | Check whether the requests share a controller or an endpoint, whether a result was left uncollected, and whether the controller schedule is still advancing. |

`ums_command` returns zero for success and one for failure. The sector
wrappers do not propagate that status. Use known data and compare bytes
when validating reads. Use a disposable image for write tests.

## Reproduce in QEMU

Run the host suite and then one isolated integration case. OVMF and the image
build tools are required for the integration runner.

```sh
bash tests/run_tests.sh
python3 tests/run_usb_concurrency_qemu.py --controller xhci --irq-mode msi \
    --work-dir /tmp/64dem-usb-msi
python3 tests/run_usb_concurrency_qemu.py --controller xhci --irq-mode polling \
    --hotplug --work-dir /tmp/64dem-usb-hotplug
```

Use a fresh or empty work directory. Keep the case's `.log`, `.trace`, and
`.stderr` together. The runner attaches a patterned read-only USB disk,
injects keyboard input, and checks bulk transfers and keyboard input on the
same controller. Add `--attach-only` to test a keyboard attached after boot.
The runner tests transport with a probe. For the normal storage path, boot
with a USB disk attached and use `disksts`:

```sh
truncate -s 16M /tmp/64dem-usb-scratch.img
./run-qemu.sh --no-gcc -- \
    -device qemu-xhci,id=usbtest \
    -device usb-kbd,bus=usbtest.0,port=1 \
    -drive if=none,id=stick,format=raw,file=/tmp/64dem-usb-scratch.img \
    -device usb-storage,bus=usbtest.0,port=2,drive=stick
```
