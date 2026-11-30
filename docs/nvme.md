# NVMe storage driver

## Discovery and command flow

[`NVMe.cpp`](../boot/kernel/drivers/storage/NVMe.cpp) scans PCI for NVMe
controllers through `nvme_discover(TimerSource &)`. The
[storage registry](../boot/kernel/drivers/storage/storage.cpp) calls it at
startup and creates an `NVMe_drive` per registered namespace.

1. Read and map memory BAR0, enable PCI memory space and bus mastering,
   and check controller capabilities. Initialization requires the NVM command
   set, support for 4 KiB pages, and at least 16 entries per queue.
2. Clear `CC.EN` and wait for `CSTS.RDY` to clear. Allocate DMA for the admin
   and I/O queue pairs plus a 4 KiB data buffer. Program `AQA`, `ASQ`, and
   `ACQ`, then enable the controller and wait for ready.
3. Create I/O completion and submission queues with admin commands, then
   identify active namespaces and their selected formats. The driver
   registers data-only formats from 512 bytes through 4 KiB and skips
   formats that require metadata or protection information.
4. Write an SQ entry and ring its tail doorbell. Poll the next CQ entry's
   phase, check command ID, submission queue ID, and completion status,
   then advance the head and ring the CQ doorbell. Queue 0 is admin and
   queue 1 is I/O. Completions are polled.

## Use from the kernel

In the guest shell, `disksts` lists registered disks, including NVMe
namespaces. The table reports native block size and native block count.
For a known registered `NVMe_drive`, prefer the status-returning methods
in [`nvme.hpp`](../boot/kernel/include/drivers/storage/nvme.hpp):

```cpp
u8 sector[512] = {};
bool ok = drive.try_read_sectors(0, 1, sector);
```

`try_write_sectors(lba, count, buffer)` uses the same 512-byte address and
length units. Supply `count * 512` bytes. LBA and count are 32-bit in this
interface. On a 4 KiB namespace, sectors 0–7 correspond to native block 0.
The driver reads that block before a partial write, updates its bounce
buffer, and writes the native block with force unit access. A failed
multi-block call can have transferred earlier blocks. The generic void
`disk_drive` wrappers log failure and do not return status.

The current implementation serializes I/O per controller, uses one native
block per command, and points PRP1 at a driver-owned DMA buffer. There is
no automatic recovery after the command path marks a controller unready.

## Diagnose by stage

| Symptom | Where to look |
| --- | --- |
| No NVMe entry in `disksts` | Check PCI class/subclass/programming interface `01/08/02` and whether the QEMU device was attached. Confirm startup reached `nvme_discover`. |
| `failed to initialize controller` | Break in `initialize`. Inspect PCI command bits, BAR0 base and size, CAP queue depth, page support, doorbell stride, DMA allocation results, and `CSTS.RDY/CFS`. |
| Controller initializes, no namespace line | Trace Identify and the active namespace list. Check NSID, block count, selected LBA format, size, metadata, and protection information. |
| `command timed out or controller failed` | Inspect `CSTS.CFS`, queue ID and doorbell offsets, DMA physical addresses, SQ tail, CQ head, and expected versus observed phase. A timeout or fatal status marks the controller unready. |
| Immediate command failure | In `submit`, capture CQ status before advancing the head. Compare completion CID and SQ ID with the submitted command. A matching completion can still carry a command error. |
| I/O works but the filesystem cannot be opened | Verify LBA 0 and partition contents independently. The boot-drive search checks for `64DM` at byte 436 of the first 512-byte sector. An initialized namespace alone does not identify a boot drive. |

## Run the QEMU read/write probe

Use a disposable checkout or copy because `make.sh` updates build artifacts.
Use a fresh scratch image. The [probe](../tests/nvme_qemu_probe.hpp) writes
sectors 7–9 and attempts to restore them. Keep real data outside this run.

```sh
truncate -s 16M /tmp/64dem-nvme-scratch.img
NVME_QEMU_PROBE=1 bash make.sh
./run-qemu.sh --no-build --no-gcc --headless -- \
    -drive if=none,id=nvmescratch,format=raw,file=/tmp/64dem-nvme-scratch.img \
    -device nvme,drive=nvmescratch,serial=64dem-nvme-test
```

Look for `[NVME-TEST] PASS` in the terminal. That means the probe read back
the pattern, verified both neighboring sectors, and restored the original
bytes. It uses the first registered NVMe drive. Leave the regular QEMU boot
disk attached and attach only the scratch NVMe device for this probe.
