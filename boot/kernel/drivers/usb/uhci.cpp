#include "uint_definitions.h"
#include "x86-64/ports.h"
#include "x86-64/paging.h"
#include "x86-64/memory/memory.h"
#include "drivers/pci/pci.h"
#include "drivers/timers/timer.hpp"
#include "drivers/usb/uhci.hpp"
#include "drivers/display/vga.h"
#include "x86-64/memory/kmalloc.h"

#define UHCI_PORT_COUNT 2
#define UHCI_CCS (1 << 0) // current connect status

#define PR (1 << 9) // port reset
#define PE (1 << 2) // port enable

#define UHCI_W1C_MASK 0x0A0A
#define UHCI_WZ_MASK  0xE000

#define UHCI_CMD_RS       0x0001
#define UHCI_CMD_HCRESET  0x0002
#define UHCI_CMD_CF       0x0040
#define UHCI_CMD_MAXP     0x0080

#define UHCI_STS_HCH      0x0020


#define UHCI_FRAME_COUNT 1024
#define UHCI_LINK_TERMINATE 0x00000001

#define CLEAR_PE ~(PE | UHCI_W1C_MASK | UHCI_WZ_MASK)

static constexpr u16 UHCI_USBLEGSUP = 0xc0;
static constexpr u16 UHCI_USBLEGSUP_RWC = 0x8f00;

typedef enum {
    UHCI_USBCMD = 0x00,  // USB command
    UHCI_USBSTS = 0x02,  // USB status
    UHCI_USBINTR = 0x04, // USB Interrupt Enable
    UHCI_FRNUM = 0x06,   // USB Frame Number
    UHCI_FLBASEADD = 0x08, // Frame List Base Address
    UHCI_SOFMOD = 0x0C, // Start Of Frame modify
    UHCI_PORTSC1 = 0x10, // USB port 1 status and control
    UHCI_PORTSC2 = 0x12 // USB port 2 status and control
} UHCI_Regs;


namespace uhci {
    namespace pid {
        constexpr u8 setup = 0x2D;
        constexpr u8 in    = 0x69;
        constexpr u8 out   = 0xE1;
    }

    namespace td {
        constexpr u32 active       = 1u << 23;
        constexpr u32 interrupt   = 1u << 24;
        constexpr u32 low_speed   = 1u << 26;
        constexpr u32 error_count = 3u << 27;
        constexpr u32 error_mask = 0x007E0000u;
        constexpr u32 actual_length_mask = 0x7FFu;
    

        // Length is encoded as (length - 1).
        // A zero-length transaction is encoded as 0x7FF.
        constexpr u32 encode_length(u32 length) {
            return length == 0 ? 0x7FFu : length - 1;
        }
    }
}

constexpr u32 UHCI_LINK_QH        = 2u;
constexpr u32 UHCI_LINK_DEPTH     = 4u;

constexpr u32 TD_ACTIVE      = 1u << 23;
constexpr u32 TD_IOC         = 1u << 24;
constexpr u32 TD_LOW_SPEED   = 1u << 26;
constexpr u32 TD_ERROR_COUNT = 3u << 27;
constexpr u32 TD_SPD         = 1u << 29;

constexpr u32 TD_ACTLEN_INIT = 0x7FFu;

uhci_controller::uhci_controller() {
    memcpy(vendor, "UHCI", sizeof(vendor));
    class_code = 0x0C;
    subclass = 0x03;
    prog_if = 0x00;
    type = IO;
    controller = {0};
    controller_type = UHCI;
    construct_controller();
}



int uhci_controller::controller_init(TimerSource &timer) {
    states = nullptr; // initialize states pointer to null and count to 0
    state_count = 0;

    anchor = nullptr;
    
    printf("UHCI I/O base: 0x%w\n", (u16)controller.io_base);

    u16 base = (u16)controller.io_base;
    if (!base || inw(base + UHCI_USBSTS) == 0xffffu) {
        printf("UHCI: I/O registers unavailable\n");
        return 1;
    }

    // Disable BIOS legacy emulation and clear its pending write-one-to-clear flags.
    if (pci_write16(controller.pci_address, UHCI_USBLEGSUP, UHCI_USBLEGSUP_RWC) != PCI_STATUS_SUCCESS) {
        printf("UHCI: failed to disable BIOS legacy support\n");
        return 1;
    }

    outw(base+UHCI_USBCMD, 0);   // send command 0 to USBCMD to halt the controller

    bool halted = false;

    u64 start = timer.read();
    u64 duration = timer.read_freq() / 100;

    while (((timer.read() - start) & timer.max_ticks) < duration) {
        if (inw(base+UHCI_USBSTS) & UHCI_STS_HCH) {   // 10 ms timeout for halting
            halted = true;
            break;
        }
    }


    if (!halted) {
        printf("UHCI: USB failed to halt\n");
        return 1;
    }

    outw(base+UHCI_USBCMD, UHCI_CMD_HCRESET);  // send command UCHI_CMD_HCRESET to USBCMD
    // to reset the controller

    bool reset = false;

    start = timer.read();

    while (((timer.read() - start) & timer.max_ticks) < duration) {
        if (!(inw(base+UHCI_USBCMD) & UHCI_CMD_HCRESET)) { // 10 ms timeout for reset
            reset = true;
            break;
        }
    }

    if (!reset) {
        printf("UHCI: controller failed to reset\n");
        return 1;
    }

    outw(base + UHCI_USBSTS, 0x003F); // Clear status bits: writing 0x003F clears 
    // the 6 defined status bits
    
    outw(base+UHCI_USBINTR, 0); // disable USB interrupts

    outw(base+UHCI_FRNUM, 0); // reset the Frame Number

    outb(base+UHCI_SOFMOD, 64); // Set the 8-bit Start Of Frame register.

    dma_ret ret = allocate_dma(4096); // allocate the 4kb Frame List
    if (ret.status != 0) {
        printf("UHCI: Frame List allocation failed\n");  // handle allocation failure 
        return 1;
    }
    frame_list = (u32 *)ret.virtual_address;

    for (int i = 0; i < UHCI_FRAME_COUNT; i++)
        frame_list[i] = UHCI_LINK_TERMINATE; // fill all the frame list entries as disabled

    u64 frame_phys = ret.physical_address;

    if (frame_phys > 0xFFFFFFFF) {
        printf("UHCI: Frame List Address too big!\n");
        return 1;
    }


    outl(base+UHCI_FLBASEADD, (u32)frame_phys); // pass the frame list 
    // physical address to the FLBASEADD register

    outw(base+UHCI_USBCMD, UHCI_CMD_RS | UHCI_CMD_CF | UHCI_CMD_MAXP);

    bool running = false;

    start = timer.read();

    while (((timer.read() - start) & timer.max_ticks) < duration) {
        if (!(inw(base+UHCI_USBSTS) & UHCI_STS_HCH)) { // 10 ms timeout for starting the controller
            running = true;
            break;
        }
    }

    if (!running) {
        printf("UHCI: failed to start the controller\n");
        return 1;
    }


    printf("UHCI: controller successfully initialized and running\n");
    return 0;
}

u16 uhci_read_port(u16 io_base, u8 port) {
    return inw(io_base + 0x10 + (port << 1));
}

u32 uhci_controller::root_port_status(u8 port) {
    if (!port || port > ports_count) return 0xffffffffu;
    return uhci_read_port((u16)controller.io_base, port - 1);
}

void uhci_controller::acknowledge_port_change(u8 port, u32 status) {
    if (!port || port > ports_count || status == 0xffffu) return;
    const u16 changes = (u16)status & 0x000au;
    if (changes) {
        const u16 value = ((u16)status & ~(UHCI_W1C_MASK | UHCI_WZ_MASK | PR)) |
                          changes;
        outw((u16)(controller.io_base + 0x10 + ((port - 1) << 1)), value);
    }
}

bool uhci_controller::retire_port(u8 port, TimerSource &timer) {
    (void)timer;
    if (!ports || !port || port > ports_count || !ports[port - 1].device)
        return true;
    const u8 address = ports[port - 1].device->address;
    for (u8 i = 0; i < state_count; ++i) {
        if (states[i].device_address != address) continue;
        uhci_address_state &state = states[i];
        if (state.interfaces) for (u16 j = 0; j < state.interfaces_count; ++j) {
            uhci_interface_state &iface = state.interfaces[j];
            if (iface.endpoints) for (u16 k = 0; k < iface.endpoint_count; ++k)
                if (iface.endpoints[k].scheduled) return false;
        }
        if (state.interfaces) for (u16 j = 0; j < state.interfaces_count; ++j) {
            uhci_interface_state &iface = state.interfaces[j];
            if (iface.endpoints) for (u16 k = 0; k < iface.endpoint_count; ++k)
                if (iface.endpoints[k].dma.virtual_address)
                    free_dma(iface.endpoints[k].dma.virtual_address);
            delete[] iface.endpoints;
        }
        delete[] state.interfaces;
        for (u8 j = i + 1; j < state_count; ++j) states[j - 1] = states[j];
        --state_count;
        if (!state_count) { delete[] states; states = nullptr; }
        return true;
    }
    return true;
}

int uhci_controller::enumrate_ports() {
    u16 io_base = (u16)controller.io_base;

    ports = new usb_port_descriptor[UHCI_PORT_COUNT]; // allocate the port descriptors
    if (ports == nullptr) // return -1 for allocation failure
        return -1;


    for (u8 port = 0; port < UHCI_PORT_COUNT; port++) {
        u16 status = uhci_read_port(io_base, port); // fill the port descriptors with port information
        ports[port].port_number = port + 1;
        ports[port].port_status = (u32)status;
        ports[port].connected = (status & UHCI_CCS); // an AND operation with UHCI_CCS to determine whether a port is connected or not
        ports[port].controller_type = UHCI;
    }


    return UHCI_PORT_COUNT; // return the number of ports
}

int uhci_controller::reset_port(u8 port, TimerSource &timer) {
    if (port < 1 || port > 2)
        return INVALID_PORT;  // invalid port index


    u16 reg = (u16)(controller.io_base + 0x10 + ((port - 1) << 1));
    u16 status = inw(reg);
    if (!(status & UHCI_CCS))
        return NO_DEVICE; // no device is connected

    // assert reset
    outw(reg, (status & 0x1FF & ~UHCI_W1C_MASK) | PR);
    wait_ms(timer, 50);

    // deassert reset
    status = inw(reg);
    outw(reg, (status & ~(PR | UHCI_W1C_MASK | UHCI_WZ_MASK)) & ~PR);
    wait_ms(timer, 10);


    // read final port state
    status = inw(reg);


    if (status & PR)
        return RESET_STILL_ASSERTED; // reset still asserted


    if (!(status & PE)) { // enable the port if not enabled after reset
        status &= ~(UHCI_W1C_MASK | UHCI_WZ_MASK);
        status |= PE;
        outw(reg, status);
        wait_ms(timer, 1);
        status = inw(reg);
    }


    if ((status & UHCI_CCS) && (status & PE) && !(status & PR))
        return RESET_SUCCESS;
    else return RESET_FAILED;
}

int uhci_controller::disable_port(u8 port, TimerSource &timer) {
    if (port < 1 || port > 2)
        return INVALID_PORT;

    u16 reg = (u16)(controller.io_base + 0x10 + ((port - 1) << 1));
    u16 status = inw(reg);

    if (status == 0xFFFF)
        return INVALID_STATUS;

    status &= CLEAR_PE;
    

    outw(reg, status);

    for (int i = 0; i < 100; i++) { // poll the status with 100 ms timeout
        status = inw(reg);
        if (!(status & PE)) 
            break;
        wait_ms(timer, 1);
    }

    return (status & PE) ? RESET_FAILED : RESET_SUCCESS;

}

enum class uhci_transfer_result {
    success,
    timeout,
    transfer_error
};

#define UHCI_TD_SPD (1u << 29)

static inline u32 uhci_actual_length(u32 status) {
    return ((status & uhci::td::actual_length_mask) + 1) & 0x7FF;
}

static inline u32 uhci_max_length(u32 token) {
    return (((token >> 21) & 0x7FF) + 1) & 0x7FF;
}

static inline bool uhci_td_failed(u32 status) {
    return !(status & uhci::td::active) &&
           (status & uhci::td::error_mask);
}

uhci_transfer_result wait_for_control_transfer(
    volatile uhci_qh *qh,
    volatile uhci_td *setup_td,
    volatile uhci_td *data_tds,
    u32 data_td_count,
    volatile uhci_td *status_td,
    u32 status_td_phys,
    TimerSource &timer,
    u32 &received_bytes
) {
    received_bytes = 0;

    bool short_packet = false;

    for (u32 elapsed = 0; elapsed < 100; elapsed++) {

        u32 setup_status = setup_td->status;

        if (uhci_td_failed(setup_status))
            return uhci_transfer_result::transfer_error;

        // Wait for SETUP to finish before processing data.
        if (setup_status & uhci::td::active) {
            wait_ms(timer, 1);
            continue;
        }

        // Process the data stage.
        if (!short_packet) {

            bool all_data_done = true;
            u32 total_received = 0;

            for (u32 i = 0; i < data_td_count; i++) {

                u32 td_status = data_tds[i].status;

                if (uhci_td_failed(td_status))
                    return uhci_transfer_result::transfer_error;

                // Stop at the first unfinished TD.
                if (td_status & uhci::td::active) {
                    all_data_done = false;
                    break;
                }

                u32 actual = uhci_actual_length(td_status);
                u32 requested = uhci_max_length(data_tds[i].token);

                total_received += actual;

                // Early short IN packet.
                if ((td_status & UHCI_TD_SPD) &&
                    actual < requested) {

                    received_bytes = total_received;

                    // Status TD was already initialized.
                    asm volatile("mfence" ::: "memory");

                    // Restart the QH at the status stage.
                    qh->element_link = status_td_phys;

                    asm volatile("mfence" ::: "memory");

                    short_packet = true;
                    break;
                }
            }

            if (!short_packet) {
                received_bytes = total_received;

                if (!all_data_done) {
                    wait_ms(timer, 1);
                    continue;
                }
            }
        }

        // Wait for the status stage.
        u32 status_status = status_td->status;

        if (uhci_td_failed(status_status))
            return uhci_transfer_result::transfer_error;

        if (!(status_status & uhci::td::active))
            return uhci_transfer_result::success;

        wait_ms(timer, 1);
    }

    return uhci_transfer_result::timeout;
}


bool wait_for_halted(u16 io_base, TimerSource &timer) {
    for (u32 elapsed = 0; elapsed < 100; elapsed++) {
        if (inw(io_base+UHCI_USBSTS) & UHCI_STS_HCH)
            return true;
        
        wait_ms(timer, 1);
    }

    return (inw(io_base+UHCI_USBSTS) & UHCI_STS_HCH) != 0;
}


bool wait_for_start(u16 io_base, TimerSource &timer) {
    for (u32 elapsed = 0; elapsed < 100; elapsed++) {
        if (!(inw(io_base+UHCI_USBSTS) & UHCI_STS_HCH))
            return true;

        wait_ms(timer, 1);
    }

    return (inw(io_base+UHCI_USBSTS) & UHCI_STS_HCH) == 0;
}

usb_device_descriptor uhci_controller::identify_device(u8 port, TimerSource &timer) {
    usb_device_descriptor device_descriptor = {0};

    u16 io_base = (u16)controller.io_base;
    const u32 low_speed_status =
        (port > ports_count ? ports[port - 1].downstream_speed == USB_SPEED_LOW :
         (uhci_read_port(io_base, port - 1) & (1u << 8)) != 0)
            ? uhci::td::low_speed : 0;
    dma_ret alloc = allocate_dma(128);
    if (alloc.status != 0) {
        printf("UHCI: setup packet allocation failed\n");
        return device_descriptor;
    }
    if (alloc.physical_address > 0xffffffff) {
        printf("UHCI: Setup packet address too big\n");
        free_dma(alloc.virtual_address);
        return device_descriptor;
    }

    uhci_qh *setup_qh = (uhci_qh *)alloc.virtual_address;
    uhci_td *setup_td = (uhci_td *)(alloc.virtual_address + 16);
    uhci_td *data_td = (uhci_td *)(alloc.virtual_address + 16 + 32);
    uhci_td *status_td = (uhci_td *)(alloc.virtual_address + 16 + 64);
    usb_setup_packet *setup = (usb_setup_packet *)(alloc.virtual_address + 16 + 64 + 32);

    *setup = {
        0x80,
        0x06,
        0x0100,
        0x0000,
        8
    };

    setup_qh->head_link = 1;
    setup_qh->element_link = (u32)(alloc.physical_address + ((u64)setup_td - alloc.virtual_address));
    setup_qh->reserved[0] = 0;
    setup_qh->reserved[1] = 0;

    setup_td->link = (u32)(alloc.physical_address + ((u64)data_td - alloc.virtual_address)) | UHCI_LINK_DEPTH;
    setup_td->status = uhci::td::active | TD_ERROR_COUNT | low_speed_status;
    setup_td->token =
        0x2D |             // SETUP PID
        (0u << 8) |        // Address 0
        (0u << 15) |       // Endpoint 0
        (0u << 19) |       // DATA0
        (7u << 21);
    setup_td->buffer = (u32)(alloc.physical_address + ((u64)setup - alloc.virtual_address));


    data_td->link = (u32)(alloc.physical_address + ((u64)status_td - alloc.virtual_address)) | UHCI_LINK_DEPTH;
    data_td->status = TD_ACTIVE |
    TD_ERROR_COUNT |
    TD_ACTLEN_INIT | low_speed_status;

    data_td->token = 
         0x69 |             // IN PID
        (0u << 8) |        // Address 0
        (0u << 15) |       // Endpoint 0
        (1u << 19) |       // DATA1
        (7u << 21);        // Up to eight bytes
    data_td->buffer = (u32)(alloc.physical_address + ((u64)setup + 8 - alloc.virtual_address));


    status_td->link = UHCI_LINK_TERMINATE;
    status_td->status =
    TD_ACTIVE |
    TD_ERROR_COUNT |
    TD_ACTLEN_INIT |
    TD_IOC | low_speed_status;

    status_td->token =
        0xE1 |             // OUT PID
        (0u << 8) |        // Address 0
        (0u << 15) |       // Endpoint 0
        (1u << 19) |       // DATA1
        (0x7FFu << 21);    // Zero-length transaction

    status_td->buffer = 0; // Unused for zero-length status

    u32 qh_phys = (u32)alloc.physical_address;


    u16 old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u));

    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: failed to halt controller\n");
        free_dma(alloc.virtual_address);
        return device_descriptor;
    }

    u32 *backup = new u32[1024];

    for (u32 i = 0; i < 1024; i++) {
        backup[i] = frame_list[i];
        frame_list[i] = qh_phys | 0x2u;
    }

    asm volatile("mfence" ::: "memory");
    outw(io_base+UHCI_USBCMD, (old_command | 1u));

    if (!wait_for_start(io_base, timer)) {
        printf("UHCI: failed to start controller\n");
        free_dma(alloc.virtual_address);
        delete[] backup;
        return device_descriptor;
    }


    u32 recieved = 0;

    auto result = wait_for_control_transfer(setup_qh, setup_td, data_td, 1, status_td,
                                            (u32)(alloc.physical_address + ((u64)status_td - alloc.virtual_address)), timer, recieved);
    if (result != uhci_transfer_result::success) {
        printf("UHCI: device descriptor transfer error\n");
        old_command = inw(io_base+UHCI_USBCMD);
        outw(io_base+UHCI_USBCMD, (old_command & ~1u));

        if (!wait_for_halted(io_base, timer)) {
            printf("UHCI: failed to halt controller\n");
            free_dma(alloc.virtual_address);
            delete[] backup;
            return device_descriptor;
        }

        for (u32 i = 0; i < 1024; i++) {
            frame_list[i] = backup[i];
        }
        asm volatile("mfence" ::: "memory");
        outw(io_base+UHCI_USBCMD, (old_command | 1u));

        if (!wait_for_start(io_base, timer)) {
            printf("UHCI: failed to start controller\n");
        }

        delete[] backup;

        free_dma(alloc.virtual_address);
        return device_descriptor;
    }

    usb_device_descriptor *desc = (usb_device_descriptor *)((u64)setup + 8);

    if (desc->bLength == 0x12 && desc->bDescriptorType == 0x01) {
        usb_device_descriptor *device_ptr = &device_descriptor;
        memcpy(device_ptr, desc, 8);

    }


    old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u));  // halt the controller temporarily

    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: failed to halt controller\n");
        free_dma(alloc.virtual_address);
        delete[] backup;
        return device_descriptor;
    }

    for (u32 i = 0; i < 1024; i++) {
        frame_list[i] = backup[i];
    }

    asm volatile("mfence" ::: "memory");
    outw(io_base+UHCI_USBCMD, (old_command | 1u)); // start the controller

    if (!wait_for_start(io_base, timer)) {
        printf("UHCI: failed to start controller\n");
    }

    delete[] backup;
    free_dma(alloc.virtual_address);
    
    return device_descriptor;
}




#define USB_PID_SETUP  0x2D
#define USB_PID_IN     0x69
#define USB_PID_OUT    0xE1


#define USB_DATA0      0
#define USB_DATA1      1


#define USB_DIR_OUT    0x00
#define USB_DIR_IN     0x80

// Link pointer flags
#define UHCI_PTR_TERM  0x01
#define UHCI_PTR_QH    0x02
#define UHCI_PTR_DEPTH 0x04

// TD status flags
#define UHCI_TD_IOC    (1u << 24)
#define UHCI_TD_ACTIVE (1u << 23)
#define UHCI_TD_LS     (1u << 26)

#define UHCI_TD_CERR(n) ((u32)(n) << 27)

// Token fields
#define UHCI_TOKEN_ADDR(addr)  ((u32)(addr) << 8)
#define UHCI_TOKEN_EP(ep)      ((u32)(ep) << 15)
#define UHCI_TOKEN_TOGGLE(t)   ((u32)(t) << 19)

#define UHCI_TOKEN_MAXLEN(len) \
    ((u32)((len) == 0 ? 0x7FF : (len) - 1) << 21)


#define UHCI_TD_SPD (1u << 29)

static u8 next_usb_address = 1;

static inline u8 allocate_usb_address(usb_port_descriptor *ports, int count) {
    for (u32 attempt = 0; attempt < 127; ++attempt) {
        const u8 address = next_usb_address;
        next_usb_address = address == 127 ? 1 : address + 1;
        bool used = false;
        for (int i = 0; i < count; ++i)
            if (ports[i].device && ports[i].device->address == address) used = true;
        if (!used) return address;
    }
    return 0;
}


usb_device uhci_controller::set_address(usb_device_descriptor &desc, TimerSource &timer, u8 port) {
    usb_device device = {0};
    if (desc.bLength != 18 || desc.bDescriptorType != 1 ||
        (desc.bMaxPacketSize0 != 8 && desc.bMaxPacketSize0 != 16 &&
         desc.bMaxPacketSize0 != 32 && desc.bMaxPacketSize0 != 64))
        return device;

    u64 size = (sizeof(uhci_td) << 1) + sizeof(uhci_qh) + sizeof(usb_setup_packet);

    u16 io_base = (u16)controller.io_base;
    const u32 low_speed_status =
        (port > ports_count ? ports[port - 1].downstream_speed == USB_SPEED_LOW :
         (uhci_read_port(io_base, port - 1) & (1u << 8)) != 0)
            ? uhci::td::low_speed : 0;
    const bool low = low_speed_status != 0;
    device.speed = low ? USB_SPEED_LOW : USB_SPEED_FULL;
    dma_ret alloc = allocate_dma(size);
    if (alloc.status != 0) {
        printf("UHCI: Set address allocation failed\n");
        device.discovered = false; // return discovery failure
        return device;
    }

    if (alloc.physical_address > 0xFFFFFFFF) {
        printf("UHCI: Set address physical address too big!\n");
        free_dma(alloc.virtual_address);
        device.discovered = false; // return discovery failure
        return device;
    }


    u64 qh_phys = alloc.physical_address;
    u64 setup_td_phys = qh_phys + sizeof(uhci_qh);
    u64 status_phys = setup_td_phys + sizeof(uhci_td);
    u64 setup_phys = status_phys + sizeof(uhci_td); 


    uhci_qh *qh = (uhci_qh *)alloc.virtual_address;
    uhci_td *setup_td = (uhci_td *)(alloc.virtual_address + sizeof(uhci_qh));
    uhci_td *status_td = (uhci_td *) ((u8 *)setup_td + sizeof(uhci_td));
    usb_setup_packet *setup = (usb_setup_packet *)((u8 *)status_td + sizeof(uhci_td));

    u8 address = allocate_usb_address(ports, device_port_count());  // allocate the usb address
    if (!address) {
        free_dma(alloc.virtual_address);
        return device;
    }

    *setup = {
        .BmRequestType = 0x00, // Host-to-device
        .bRequest = 0x05, // Set Address
        .wValue = address, // the assigned usb address
        .wIndex = 0,
        .wLength = 0
    };

    // initializing the qh
    *qh = {};

    qh->head_link = UHCI_PTR_TERM;
    qh->element_link = (u32)setup_td_phys;


    // initializing the setup_td
    *setup_td = {};

    setup_td->link = ((u32)status_phys) | UHCI_PTR_DEPTH;

    setup_td->status =
        UHCI_TD_ACTIVE |
        UHCI_TD_CERR(3) | low_speed_status;

    setup_td->token =
        USB_PID_SETUP |
        UHCI_TOKEN_ADDR(0) |
        UHCI_TOKEN_EP(0) |
        UHCI_TOKEN_TOGGLE(USB_DATA0) |
        UHCI_TOKEN_MAXLEN(8);

    setup_td->buffer = (u32)setup_phys;


    // initializing the status_td
    *status_td = {};


    status_td->link = UHCI_LINK_TERMINATE;

    status_td->status =
        UHCI_TD_ACTIVE |
        UHCI_TD_CERR(3) | low_speed_status;

    status_td->token = 
        USB_PID_IN |
        UHCI_TOKEN_ADDR(0) |
        UHCI_TOKEN_EP(0) |
        UHCI_TOKEN_TOGGLE(USB_DATA1) |
        UHCI_TOKEN_MAXLEN(0);

    status_td->buffer = 0;
        

    u16 old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u)); // halt the controller temporarily

    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: controller failed to halt\n");
        free_dma(alloc.virtual_address);
        device.discovered = false;
        return device;
    }

    u32 *backup = new u32[1024];

    for (int i = 0; i < 1024; i++) {
        backup[i] = frame_list[i];
        frame_list[i] = qh_phys | 0x02u;
    }

    asm volatile("mfence" ::: "memory");
    outw(io_base+UHCI_USBCMD, old_command | 1u); // start the controller

    if (!wait_for_start(io_base, timer)) {
        printf("UHCI: controller failed to start\n");
        free_dma(alloc.virtual_address);
        delete[] backup;
        device.discovered = false;
        return device;
    }

    u32 recieved = 0;
    auto result = wait_for_control_transfer(qh, setup_td, nullptr, 0, status_td,
                                            (u32)status_phys, timer, recieved);
    if (result != uhci_transfer_result::success) {
        printf("UHCI: set address error\n");
        old_command = inw(io_base+UHCI_USBCMD);
        outw(io_base+UHCI_USBCMD, (old_command & ~1u)); // halt the controller

        if (!wait_for_halted(io_base, timer)) {
            printf("UHCI: controller failed to halt\n");
            free_dma(alloc.virtual_address);
            delete[] backup;
            device.discovered = false;
            return device;
        }

        for (int i = 0; i < 1024; i++) 
            frame_list[i] = backup[i];
        
        asm volatile("mfence" ::: "memory");

        outw(io_base+UHCI_USBCMD, old_command | 1u); // start the controller

        if (!wait_for_start(io_base, timer)) {
            printf("UHCI: controller failed to start\n");
        }
        next_usb_address = address;

        free_dma(alloc.virtual_address);
        delete[] backup;
        device.discovered = false;
        return device;
    }

    device.address = address; // save the usb address

    wait_ms(timer, 2);

    old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u)); // halt the controller temporarily

    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: controller failed to halt\n");
        free_dma(alloc.virtual_address);
        device.discovered = false;
        return device;
    }

    for (int i = 0; i < 1024; i++) 
        frame_list[i] = backup[i];

    asm volatile("mfence" ::: "memory");
    outw(io_base+UHCI_USBCMD, old_command | 1u); // start the controller

    if (!wait_for_start(io_base, timer)) {
        printf("UHCI: controller failed to start\n");
        free_dma(alloc.virtual_address);
        delete[] backup;
        device.discovered = false;
        return device;
    }

    free_dma(alloc.virtual_address);

    size = sizeof(uhci_qh) + (sizeof(uhci_td) * 5) + 8 + 18;

    alloc = allocate_dma(size);
    if (alloc.status != 0) {
        printf("UHCI: GET DESCRIPTOR allocation failed\n");
        device.discovered = false; // return discovery failure
        return device;
    }

    if (alloc.physical_address > 0xFFFFFFFF) {
        printf("UHCI: GET DESCRIPTOR physical address too big!\n");
        free_dma(alloc.virtual_address);
        device.discovered = false; // return discovery failure
        return device;
    }

    qh_phys = alloc.physical_address;
    setup_td_phys = alloc.physical_address + sizeof(uhci_qh);
    u64 data_td_phys = setup_td_phys + sizeof(uhci_td);
    status_phys = data_td_phys + (sizeof(uhci_td) * 3);
    setup_phys = status_phys + sizeof(uhci_td);
    u64 desc_phys = setup_phys + 8;

    qh = (uhci_qh *)alloc.virtual_address;
    setup_td = (uhci_td *)(alloc.virtual_address + sizeof(uhci_qh));
    uhci_td *data_tds = (uhci_td *)((u8 *)setup_td + sizeof(uhci_td));
    status_td = (uhci_td *)((u8 *)data_tds + (sizeof(uhci_td) * 3));
    setup = (usb_setup_packet *)((u8 *)status_td + sizeof(uhci_td));

    *setup = {
        .BmRequestType = 0x80, // device to host
        .bRequest = 0x06,
        .wValue = 0x0100,
        .wIndex = 0,
        .wLength = 18
    };


    u32 common_status =
        uhci::td::active |
        uhci::td::error_count;

    if (port > ports_count ? ports[port - 1].downstream_speed == USB_SPEED_LOW :
         (uhci_read_port(io_base, port - 1) & (1u << 8)) != 0)
        common_status |= uhci::td::low_speed;


    // SETUP TD
    setup_td->link = data_td_phys | UHCI_PTR_DEPTH;

    setup_td->status = common_status;

    setup_td->token =
        USB_PID_SETUP |
        UHCI_TOKEN_ADDR(address) |
        UHCI_TOKEN_EP(0) |
        UHCI_TOKEN_TOGGLE(USB_DATA0) |
        UHCI_TOKEN_MAXLEN(8);

    setup_td->buffer = (u32)setup_phys;

    u8 max_packet_size = desc.bMaxPacketSize0;
    u32 data_td_count = (18u + max_packet_size - 1u) / max_packet_size;

    // DATA TDs
    u32 offset = 0;
    u8 toggle = USB_DATA1;

    for (u32 i = 0; i < data_td_count; i++) {
        u32 remaining = 18 - offset;
        u32 length = remaining < max_packet_size
                  ? remaining
                : max_packet_size;

        bool last = (i == data_td_count - 1);

        data_tds[i].link =
            last
                ? status_phys | UHCI_PTR_DEPTH
                : data_td_phys +
                (i + 1) * sizeof(uhci_td) |
                UHCI_PTR_DEPTH;

        data_tds[i].status =
            common_status | (last ? 0 : UHCI_TD_SPD);

        data_tds[i].token =
            USB_PID_IN |
            UHCI_TOKEN_ADDR(address) |
            UHCI_TOKEN_EP(0) |
            UHCI_TOKEN_TOGGLE(toggle) |
            UHCI_TOKEN_MAXLEN(length);

        data_tds[i].buffer = desc_phys + offset;

        offset += length;
        toggle ^= 1;
    }


// STATUS TD
    status_td->link = UHCI_PTR_TERM;

    status_td->status =
        common_status |
        uhci::td::interrupt;

    status_td->token =
        USB_PID_OUT |
        UHCI_TOKEN_ADDR(address) |
        UHCI_TOKEN_EP(0) |
        UHCI_TOKEN_TOGGLE(USB_DATA1) |
        UHCI_TOKEN_MAXLEN(0);

    status_td->buffer = 0;


    // QH
    qh->head_link = UHCI_PTR_TERM;
    qh->element_link = (u32)setup_td_phys;

    old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u)); // halt the controller temporarily

    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: controller failed to halt\n");
        free_dma(alloc.virtual_address);
        device.discovered = false;
        return device;
    }

    for (int i = 0; i < 1024; i++) 
        frame_list[i] = qh_phys | 0x2u;

    asm volatile("mfence" ::: "memory");
    outw(io_base+UHCI_USBCMD, old_command | 1u); // start the controller

    if (!wait_for_start(io_base, timer)) {
        printf("UHCI: controller failed to start\n");
        free_dma(alloc.virtual_address);
        delete[] backup;
        device.discovered = false;
        return device;
    }

    result = wait_for_control_transfer(qh, setup_td, data_tds, data_td_count,
                                       status_td, status_phys, timer, recieved);
    if (result != uhci_transfer_result::success) {
        printf("UHCI: GET DESCRIPTOR error\n");
        old_command = inw(io_base+UHCI_USBCMD);
        outw(io_base+UHCI_USBCMD, (old_command & ~1u)); // halt the controller

        if (!wait_for_halted(io_base, timer)) {
            printf("UHCI: controller failed to halt\n");
            free_dma(alloc.virtual_address);
            delete[] backup;
            device.discovered = false;
            return device;
        }

        for (int i = 0; i < 1024; i++) 
            frame_list[i] = backup[i];
        
        asm volatile("mfence" ::: "memory");

        outw(io_base+UHCI_USBCMD, old_command | 1u); // start the controller

        if (!wait_for_start(io_base, timer)) {
            printf("UHCI: controller failed to start\n");
        }

        int rests = reset_port(port, timer);
        if (rests != 0) {
            printf("UHCI: failed to reset port 0x%b\n", port);
        } else {
            next_usb_address = address;
        }

        free_dma(alloc.virtual_address);
        delete[] backup;
        device.discovered = false;
        device.address = 0;
        return device;
    }


    usb_device_descriptor *desc_ptr = (usb_device_descriptor *)((u8 *)setup + 8);
    bool valid_descriptor = recieved == 18 &&
        desc_ptr->bDescriptorType == 0x01 && desc_ptr->bLength == 18;
    if (valid_descriptor) {
        memcpy(&desc, desc_ptr, 18);
    }

    old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u));
    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: failed to halt controller\n");
        free_dma(alloc.virtual_address);
        delete[] backup;
        device.discovered = false;
        return device;
    }

    for (u32 i = 0; i < 1024; i++) {
        frame_list[i] = backup[i];
    }

    asm volatile("mfence" ::: "memory");
    outw(io_base+UHCI_USBCMD, (old_command | 1u)); // start the controller

    if (!wait_for_start(io_base, timer)) {
        printf("UHCI: failed to start controller\n");
    }

    delete[] backup;
    free_dma(alloc.virtual_address);
    
    device.discovered = valid_descriptor;
    device.descriptor = desc;
    return device;
}


void *uhci_controller::usb_send_packet(usb_setup_packet packet, u32 maxpacketsize, u64 length, u8 address, TimerSource &timer, u8 port) {
    if (!prepare_control(timer)) return nullptr;

    if (!maxpacketsize || length != packet.wLength || length > 4096 ||
        (length && !(packet.BmRequestType & IN)))
        return nullptr;
    u16 io_base = (u16)controller.io_base;
    const u32 low_speed_status =
        (port > ports_count ? ports[port - 1].downstream_speed == USB_SPEED_LOW :
         (uhci_read_port(io_base, port - 1) & (1u << 8)) != 0)
            ? uhci::td::low_speed : 0;
    u32 data_td_count = 0;

    if (maxpacketsize)
        data_td_count = (length + maxpacketsize-1) / maxpacketsize;

    u64 size = ((data_td_count + 2) * sizeof(uhci_td)) + sizeof(uhci_qh) + length + 8;
    
    dma_ret alloc = allocate_dma(size);

    if (alloc.status != 0) {
        printf("UHCI: packet allocation failed\n");
        return nullptr;
    }

    if (alloc.physical_address > 0xFFFFFFFF) {
        printf("UHCI: packet physical address too big!\n");
        free_dma(alloc.virtual_address);
        return nullptr;
    }

    u32 qh_phys = (u32)alloc.physical_address;
    u32 setup_td_phys = qh_phys + sizeof(uhci_qh);
    u32 data_td_phys = setup_td_phys + sizeof(uhci_td);

    u32 status_td_phys = data_td_phys + (sizeof(uhci_td) * data_td_count);
    u32 setup_phys = status_td_phys + sizeof(uhci_td);
    u32 desc_phys = setup_phys + 8;

    uhci_qh *qh = (uhci_qh *)alloc.virtual_address;
    uhci_td *setup_td = (uhci_td *)((u8 *)qh + sizeof(uhci_qh));
    uhci_td *data_td = nullptr;
    if (data_td_count) 
        data_td = (uhci_td *)((u8 *)setup_td + sizeof(uhci_td));

    uhci_td *status_td = (uhci_td *)((u8 *)setup_td + sizeof(uhci_td) + (sizeof(uhci_td) * data_td_count));
        
    usb_setup_packet *setup = (usb_setup_packet *)((u8 *)status_td + sizeof(uhci_td));

    *setup = packet;

    *setup_td = {};

    setup_td->link = data_td ? data_td_phys : status_td_phys;
    setup_td->token =
        USB_PID_SETUP |
        UHCI_TOKEN_ADDR(address) |
        UHCI_TOKEN_EP(0) |
        UHCI_TOKEN_TOGGLE(USB_DATA0) |
        UHCI_TOKEN_MAXLEN(8);

    setup_td->status =
        UHCI_TD_ACTIVE |
        UHCI_TD_CERR(3) | low_speed_status;

    setup_td->buffer = setup_phys;

    if (data_td) {
        // DATA TDs
        u32 offset = 0;
        u8 toggle = USB_DATA1;

        for (u32 i = 0; i < data_td_count; i++) {
            u32 remaining = length - offset;
            u32 length = remaining < maxpacketsize
                     ? remaining
                    : maxpacketsize;

            bool last = (i == data_td_count - 1);

            data_td[i].link =
                last
                    ? status_td_phys | UHCI_PTR_DEPTH
                 : data_td_phys +
                  (i + 1) * sizeof(uhci_td) |
                 UHCI_PTR_DEPTH;

            data_td[i].status =
                UHCI_TD_ACTIVE | UHCI_TD_CERR(3) | low_speed_status |
                (last ? 0 : UHCI_TD_SPD);

            data_td[i].token =
                USB_PID_IN |
                UHCI_TOKEN_ADDR(address) |
                UHCI_TOKEN_EP(0) |
                UHCI_TOKEN_TOGGLE(toggle) |
                UHCI_TOKEN_MAXLEN(length);

            data_td[i].buffer = desc_phys + offset;

            offset += length;
            toggle ^= 1;
        }
    }

    *status_td = {};

    status_td->status =
        UHCI_TD_ACTIVE |
        UHCI_TD_CERR(3) | low_speed_status;

    bool data_in = setup->BmRequestType & 0x80;
    bool has_data = setup->wLength != 0;

    bool status_in = !has_data || !data_in;
    u8 status_pid = status_in ? USB_PID_IN : USB_PID_OUT;

    status_td->token =
        status_pid |
        UHCI_TOKEN_ADDR(address) |
        UHCI_TOKEN_EP(0) |
        UHCI_TOKEN_TOGGLE(USB_DATA1) |
        UHCI_TOKEN_MAXLEN(0);

    status_td->buffer = 0;

    status_td->link = UHCI_LINK_TERMINATE;

    *qh = {};

    // Keep existing endpoint queues reachable during the synchronous EP0 wait.
    qh->head_link = anchor ? (anchor_phys | 2u) : UHCI_LINK_TERMINATE;
    qh->element_link = setup_td_phys;


    u16 old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u)); // halt the controller temporarily

    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: controller failed to halt\n");
        free_dma(alloc.virtual_address);
        return nullptr;
    }

    u32 *backup = new u32[1024];

    for (int i = 0; i < 1024; i++) {
        backup[i] = frame_list[i];
        frame_list[i] = qh_phys | 0x2u;
    }

    asm volatile("mfence" ::: "memory");
    outw(io_base+UHCI_USBCMD, old_command | 1u); // start the controller

    if (!wait_for_start(io_base, timer)) {
        printf("UHCI: controller failed to start\n");
        free_dma(alloc.virtual_address);
        delete[] backup;
        return nullptr;
    }

    u32 recieved = 0;
    auto result = wait_for_control_transfer(qh, setup_td, data_td, data_td_count,
                                            status_td, status_td_phys, timer, recieved);
    if (result != uhci_transfer_result::success) {
        printf("UHCI: send packet error\n");
        old_command = inw(io_base+UHCI_USBCMD);
        outw(io_base+UHCI_USBCMD, (old_command & ~1u)); // halt the controller

        if (!wait_for_halted(io_base, timer)) {
            printf("UHCI: controller failed to halt\n");
            free_dma(alloc.virtual_address);
            delete[] backup;
            return nullptr;
        }

        for (int i = 0; i < 1024; i++) 
            frame_list[i] = backup[i];
        
        asm volatile("mfence" ::: "memory");

        outw(io_base+UHCI_USBCMD, old_command | 1u); // start the controller

        if (!wait_for_start(io_base, timer)) {
            printf("UHCI: controller failed to start\n");
        }


        free_dma(alloc.virtual_address);
        delete[] backup;
        return nullptr;
    }

    wait_ms(timer, 2);

    old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u));
    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: failed to halt controller\n");
        free_dma(alloc.virtual_address);
        delete[] backup;
        return nullptr;
    }

    for (u32 i = 0; i < 1024; i++) {
        frame_list[i] = backup[i];
    }

    asm volatile("mfence" ::: "memory");
    outw(io_base+UHCI_USBCMD, (old_command | 1u)); // start the controller

    if (!wait_for_start(io_base, timer)) {
        printf("UHCI: failed to start controller\n");
        free_dma(alloc.virtual_address);
        delete[] backup;
        return nullptr;
    }

    delete[] backup;
    

    if ((packet.BmRequestType & 0x60) == 0x20 && recieved != length) {
        free_dma(alloc.virtual_address);
        return nullptr;
    }
    if (length) {
        void *ptr0 = (void *)((u8 *)setup + 8);
        void *ptr1 = kmalloc(length);
        if (ptr1 == nullptr) {
            free_dma(alloc.virtual_address);
            return nullptr;
        }
        memcpy(ptr1, ptr0, length);
        free_dma(alloc.virtual_address);
        return ptr1;
    } else { 
        free_dma(alloc.virtual_address);
        return (void *)1;
    }

}

static inline uhci_address_state *allocate_state(uhci_address_state *states, u8 state_count, usb_device device) {
    if (state_count == 0) {
        states = new uhci_address_state[1];
        states->interfaces = nullptr;
        states->device_address = device.address;
        states->interfaces_count = device.usb_interface_count;
        return states;
    } // if state_count is 0, allocate states

    u64 old_size = state_count * sizeof(uhci_address_state);
    u64 new_size = old_size + sizeof(uhci_address_state);
    states = (uhci_address_state *)krealloc(states, old_size, new_size); // else increase the former allocation
    states[state_count].interfaces = nullptr;
    states[state_count].interfaces_count = device.usb_interface_count;
    states[state_count].device_address = device.address;
    return states;
}

#define ALIGN_UP(value, alignment) \
    (((value) + ((alignment) - 1)) & ~((alignment) - 1))

uhci_endpoint_state uhci_controller::configure_endpoint(usb_device device, u16 endpoint_index, u16 interface_index, TimerSource &timer) {
    uhci_endpoint_state endpoint = {0};
    u16 io_base = (u16)controller.io_base;

    u32 max_packet_size = device.interfaces[interface_index].endpoints[endpoint_index].max_packet_size;
    u8 interval = device.interfaces[interface_index].endpoints[endpoint_index].interval;

    u64 size = sizeof(uhci_td) + sizeof(uhci_qh) + 16 + ALIGN_UP(max_packet_size, 16);
    dma_ret alloc = allocate_dma(size);

    if (alloc.status != 0) {
        printf("UHCI: configure_endpoint allocation error\n");
        endpoint.dma = alloc;
        return endpoint;
    }

    if (alloc.physical_address > 0xFFFFFFFF) {
        printf("UHCI: configure_endpoint allocation physical address too big\n");
        free_dma(alloc.virtual_address);
        alloc.status = 1;
        endpoint.dma = alloc;
        return endpoint;
    }


    endpoint.dma = alloc;
    endpoint.max_packet_size = max_packet_size;
    endpoint.interval = interval;
    endpoint.data_toggle = 0;
    endpoint.device_address = device.address;
    endpoint.endpoint_address = device.interfaces[interface_index].endpoints[endpoint_index].address;
    
    endpoint.speed = device.speed;
    endpoint.transfer_type = device.interfaces[interface_index].endpoints[endpoint_index].transfer_type;

    u32 qh_phys = (u32)alloc.physical_address;
    u32 td_phys = qh_phys + sizeof(uhci_qh);
    u32 buffer_phys = td_phys + 32;

    endpoint.buffer_phys = buffer_phys;
    endpoint.qh_phys = qh_phys;
    endpoint.td_phys = td_phys;

    uhci_qh *qh = (uhci_qh *)alloc.virtual_address;
    uhci_td *td = (uhci_td *)(alloc.virtual_address + sizeof(uhci_qh));

    endpoint.qh = qh;
    endpoint.td = td;

    *qh = {};

    *td = {};

    qh->head_link = 0x01;
    qh->element_link = 0x01;

    endpoint.scheduled = false;

    if (!anchor) {

        alloc = allocate_dma(sizeof(uhci_qh));
        if (alloc.status != 0) {
            printf("UHCI: configure_endpoint allocation error\n");
            return endpoint;
        }

        if (alloc.physical_address > 0xFFFFFFFF) {
            printf("UHCI: configure_endpoint allocation physical address too big\n");
            free_dma(alloc.virtual_address);
            return endpoint;
        }


        anchor_phys = (u32)alloc.physical_address;
        anchor = (uhci_qh *)alloc.virtual_address;

        anchor->element_link = 1;
        anchor->head_link = 1;

        u16 old_command = inw(io_base+UHCI_USBCMD);
        outw(io_base+UHCI_USBCMD, (old_command & ~1u));
        if (!wait_for_halted(io_base, timer)) {
            printf("UHCI: controller failed to halt\n");
            anchor = nullptr;
            free_dma(alloc.virtual_address);
            return endpoint;
        }

        for (int i = 0; i < 1024; i++) 
            frame_list[i] = anchor_phys | 0x2u;

        asm volatile("mfence" ::: "memory");

        outw(io_base+UHCI_USBCMD, (old_command | 1u));
        if (!wait_for_start(io_base, timer)) {
            printf("UHCI: controller failed to start\n");

        }
    }
    return endpoint;
}

int uhci_controller::configure_endpoints(usb_device device, u16 bConfigurationValue, u32 maxpacketsize, u8 address, TimerSource &timer) {
    states = allocate_state(states, state_count, device);
    state_count++;


    u16 interfaces_count = states[state_count-1].interfaces_count;
    // we wanna use state_count-1 because state_count represents the highest object
    states[state_count-1].interfaces = new uhci_interface_state[interfaces_count]{};

    for (u16 i = 0; i < interfaces_count; i++) {
        states[state_count-1].interfaces[i].interface_number = device.interfaces[i].descriptor.bInterfaceNumber;
        states[state_count-1].interfaces[i].endpoint_count = device.interfaces[i].endpoint_count;
        states[state_count-1].interfaces[i].endpoints = new uhci_endpoint_state[device.interfaces[i].endpoint_count]{};
        for (u16 j = 0; j < states[state_count-1].interfaces[i].endpoint_count; j++) {
            states[state_count-1].interfaces[i].endpoints[j] = configure_endpoint(device, j, i, timer);
            if (states[state_count-1].interfaces[i].endpoints[j].dma.status != 0)
                return 1;
        }
    }

    return 0;
}

bool uhci_controller::link_qh(uhci_endpoint_state &ep, TimerSource &timer) {
    if (!anchor || !ep.qh)
        return false;

    u16 io_base = (u16)controller.io_base;

    u16 old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u));
    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: controller failed to halt\n");
        return false;
    }

    ep.qh->head_link = anchor->head_link;
    anchor->head_link = ep.qh_phys | 0x02u;
    ep.scheduled = true;

    asm volatile("mfence" ::: "memory");

    outw(io_base+UHCI_USBCMD, (old_command | 1u));
    if (!wait_for_start(io_base, timer)) {
        printf("UHCI: controller failed to start\n");
        ep.scheduled = false;
        return false;
    }

    return true;
}


bool uhci_controller::unlink_qh(uhci_endpoint_state &ep, TimerSource &timer) {
    if (!anchor || !ep.qh)
        return false;

    if (!ep.scheduled)
        return true;

    u16 io_base = (u16)controller.io_base;

    u16 old_command = inw(io_base+UHCI_USBCMD);
    outw(io_base+UHCI_USBCMD, (old_command & ~1u));
    if (!wait_for_halted(io_base, timer)) {
        printf("UHCI: controller failed to halt\n");
        return false;
    }

    uhci_qh *previous = anchor;
    for (;;) {
        u32 link = previous->head_link;

        if (link & 1u)
            return false;

        if (!(link & 2u))
            return false;

        u32 next_phys = link & ~0x0f;
        if (next_phys == ep.qh_phys) {
            previous->head_link = ep.qh->head_link;

            ep.qh->head_link = 1;
            ep.scheduled = false;
            
            outw(io_base+UHCI_USBCMD, (old_command | 1u));
            if (!wait_for_start(io_base, timer)) {
                printf("UHCI: controller failed to start\n");
                return false;
            }

            return true;
        }

        u64 next_virt = dma_phys_to_virt((u64)next_phys);
        if (next_virt == 0 || next_virt == 1)
            return false;

        previous = (uhci_qh *)next_virt;
    }
}


usb_transfer_result uhci_controller::start_transfer(usb_async_request &async, u32 endpoint_address, void *buffer, u32 length, TimerSource &timer) {
    (void)timer;

    usb_transfer_result transfer = {0};

    transfer.controller_type = UHCI;
    transfer.controller_index = controller.index;

    transfer.endpoint_handle = endpoint_address;

    u8 port_index = (u8)((endpoint_address & 0xFF0000) >> 16);
    u8 interface_index = (u8)((endpoint_address & 0x00FF00) >> 8);
    u8 endpoint_index = (u8)(endpoint_address & 0x0000FF);

    if (controller.needs_reinit || (endpoint_address >> 24) || !ports ||
        port_index >= (u32)device_port_count()) {
        transfer.status_code = FAILED;
        return transfer;
    }

    if (!ports[port_index].connected || (ports[port_index].root_port &&
        !downstream_root_connected(ports[port_index]))) {
        printf("UHCI: error: invalid device port 0x%b not connected\n", ports[port_index].port_number);
        transfer.status_code = NOT_CONNECTED;
        return transfer; // return 1 for failure
    }

    if (!ports[port_index].device || !ports[port_index].device->discovered) {
        printf("UHCI: error: the device on port 0x%b was not discovered\n", ports[port_index].port_number);
        transfer.status_code = NOT_DISCOVERED;
        return transfer; 
    }

    u8 device_address = ports[port_index].device->address;
    uhci_address_state *state = nullptr;
    for (u8 i = 0; i < state_count; i++) {
        if (states[i].device_address == device_address) 
            state = &states[i];
    }

    if (!state) {
        printf("UHCI: error: no matching address_state found for device_address 0x%b\n", device_address);
        transfer.status_code = NO_ADDRESS;
        return transfer;
    }

    if (!state->interfaces || interface_index >= state->interfaces_count ||
        !state->interfaces[interface_index].endpoints ||
        endpoint_index >= state->interfaces[interface_index].endpoint_count) {
        transfer.status_code = FAILED;
        return transfer;
    }
    uhci_endpoint_state &ep = state->interfaces[interface_index].endpoints[endpoint_index];
    if (!anchor || ep.scheduled || !ep.qh || !ep.td || !ep.max_packet_size ||
        ep.max_packet_size > (ep.speed == USB_SPEED_LOW ? 8 : 64) ||
        !(ep.endpoint_address & 0x0fu)) {
        transfer.status_code = FAILED;
        return transfer;
    }


    if (length > ep.max_packet_size) {
        transfer.status_code = INVALID_LENGTH;
        return transfer;
    }

    if (length > 0 && !(ep.endpoint_address & 0x80u) && buffer == nullptr) {
        transfer.status_code = FAILED;
        return transfer;
    }

    if (ep.transfer_type != 2 && ep.transfer_type != 3) {
        transfer.status_code = FAILED;
        return transfer;
    }

    for (const auto &other : requests) {
        if (&other != &async && other.active && other.endpoint == &ep) {
            transfer.status_code = TRANSFER_BUSY;
            return transfer;
        }
    }

    const bool in = (ep.endpoint_address & 0x80u) != 0;
     
    *ep.td = {};

    ep.td->link = 1; // End of TD chain
    ep.td->buffer = ep.buffer_phys;

    ep.td->token =
        (in ? uhci::pid::in : uhci::pid::out) |
        ((u32)ep.device_address << 8) |
        ((u32)(ep.endpoint_address & 0x0fu) << 15) |
        ((u32)(ep.data_toggle & 1u) << 19) |
        (uhci::td::encode_length(length) << 21);

    ep.td->status =
        TD_ACTLEN_INIT |
        uhci::td::interrupt |
        uhci::td::active |
        uhci::td::error_count |
        (ep.speed == USB_SPEED_LOW ? uhci::td::low_speed : 0);

    void *dma_buffer = (void *)(ep.dma.virtual_address + (ep.buffer_phys - ep.dma.physical_address));
    if (!in && length) 
        memcpy(dma_buffer, buffer, length);

    ep.qh->element_link = ep.td_phys;
    asm volatile("mfence" ::: "memory");

    async.endpoint = &ep;
    async.dma_buffer = dma_buffer;
    async.in = in;
    transfer_phase(async, 10);
    transfer.status_code = TRANSFER_PENDING;
    return transfer;
}

void uhci_controller::advance_transfer(usb_async_request &async, TimerSource &timer) {
    auto &ep = *(uhci_endpoint_state *)async.endpoint;
    const u16 base = (u16)controller.io_base;
    const u8 port_index = (u8)(async.result.endpoint_handle >> 16);
    bool detached = false;
    if (ports && port_index < (u32)device_port_count()) {
        const auto &port = ports[port_index];
        detached = port.root_port ? !port.connected || !downstream_root_connected(port) :
                   !(root_port_status(port.port_number) & UHCI_CCS) || port.hotplug_pending;
        if (detached) {
            ports[port_index].connected = false;
            ports[port_index].hotplug_pending = true;
            async.cancel = true; // Continue through schedule unlink before completing.
        }
    }
    auto fail = [&](int code) {
        printf("UHCI: async transfer failed status=%d phase=%u port=%u\n",
               code, async.phase, (async.result.endpoint_handle >> 16) + 1u);
        controller.needs_reinit = true;
        transfer_complete(async, code);
    };
    if (controller.needs_reinit) { fail(FAILED); return; }
    switch (async.phase) {
    case 10:
        if (!acquire_schedule(async)) return;
        async.saved_command = inw(base + UHCI_USBCMD);
        outw(base + UHCI_USBCMD, (u16)(async.saved_command & ~1u));
        transfer_phase(async, 1);
        return;
    case 1:
        if (!(inw(base + UHCI_USBSTS) & UHCI_STS_HCH)) {
            if (phase_expired(async, timer, 100)) fail(LINK_ERROR);
            return;
        }
        ep.qh->head_link = anchor->head_link;
        asm volatile("mfence" ::: "memory");
        anchor->head_link = ep.qh_phys | 2u;
        ep.scheduled = true;
        asm volatile("mfence" ::: "memory");
        outw(base + UHCI_USBCMD, (u16)(async.saved_command | 1u));
        transfer_phase(async, 2);
        return;
    case 2:
        if (inw(base + UHCI_USBSTS) & UHCI_STS_HCH) {
            if (phase_expired(async, timer, 100)) fail(LINK_ERROR);
            return;
        }
        release_schedule(async);
        transfer_phase(async, 3);
        return;
    case 3:
        if (((volatile uhci_td *)ep.td)->status & uhci::td::active) {
            if (!async.cancel && !transfer_expired(async, timer)) return;
        }
        if (!acquire_schedule(async)) return;
        async.saved_command = inw(base + UHCI_USBCMD);
        outw(base + UHCI_USBCMD, (u16)(async.saved_command & ~1u));
        transfer_phase(async, 4);
        return;
    case 4: {
        if (!(inw(base + UHCI_USBSTS) & UHCI_STS_HCH)) {
            if (phase_expired(async, timer, 100)) fail(UNLINK_ERROR);
            return;
        }
        volatile uhci_qh *previous = anchor;
        bool found = false;
        for (u32 i = 0; i < 4096; ++i) {
            const u32 link = previous->head_link;
            if ((link & 1u) || !(link & 2u)) break;
            const u32 phys = link & ~15u;
            if (phys == ep.qh_phys) {
                previous->head_link = ep.qh->head_link;
                found = true;
                break;
            }
            u64 address = dma_phys_to_virt(phys);
            if (!address || address == 1) break;
            previous = (volatile uhci_qh *)address;
        }
        if (!found) { fail(UNLINK_ERROR); return; }
        ep.scheduled = false;
        ep.qh->head_link = 1;
        ep.qh->element_link = 1;
        asm volatile("mfence" ::: "memory");
        outw(base + UHCI_USBCMD, (u16)async.saved_command);
        transfer_phase(async, 6);
        return;
    }
    case 6: {
        if ((async.saved_command & 1u) && (inw(base + UHCI_USBSTS) & UHCI_STS_HCH)) {
            if (phase_expired(async, timer, 100)) fail(UNLINK_ERROR);
            return;
        }
        const u32 status = ((volatile uhci_td *)ep.td)->status;
        async.result.hardware_status = status;
        if (detached) {
            transfer_complete(async, NOT_CONNECTED);
        } else if (status & uhci::td::active) {
            transfer_complete(async, async.cancel ? TRANSFER_CANCELLED : TIMEOUT);
        } else if (status & 0x00760000u) { // Terminal errors, excluding NAK.
            fail(FAILED);
        } else {
            ep.data_toggle ^= 1u;
            const u32 actual = ((status & 0x7ffu) + 1u) & 0x7ffu;
            if (actual > async.length) { fail(INVALID_LENGTH); return; }
            async.result.actual_length = actual;
            transfer_complete(async, TRANSFER_SUCCESS);
        }
        return;
    }
    default: fail(FAILED); return;
    }
}
