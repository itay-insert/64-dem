#pragma once
#include "drivers/pci/pci.h"
#include "drivers/devdef.h"
#include "drivers/timers/timer.hpp"
#include "x86-64/memory/dma.h"
#include "drivers/usb/irq.hpp"


#define NEEDS_REINIT 0
#define LINK_ISSUE 1
#define ADDRESS_DEVICE_TIMEOUT 2
#define DISABLE_SLOT_ERROR 3
#define GET_DESC_TIMEOUT 4
#define RESTORATION_FAILURE 5
#define EVAL_CONTEXT_TIMEOUT 6


#define OUT 0x00
#define IN 0x80
#define GET_DESCRIPTOR 0x06

#define MMIO 0
#define IO 1

// if reset return code > 0 == failure
#define RESET_SUCCESS 0
#define NO_DEVICE 1
#define RESET_STILL_ASSERTED 2
#define RESET_FAILED 3
#define INVALID_PORT 4
#define CONTROLLER_HALTED 5
#define COMPANION_REQUIRED 6
#define PORT_BUSY 7
#define OVER_CURRENT_CONDITION 8
#define OLD_FLAG_DID_NOT_CLEAR 9
#define INVALID_STATUS 10

#define TRANSFER_SUCCESS 0
#define NOT_CONNECTED 1
#define NOT_DISCOVERED 2
#define NO_ADDRESS 3
#define LINK_ERROR 4
#define UNLINK_ERROR 5
#define TIMEOUT 6
#define FAILED 7
#define INVALID_LENGTH 8
#define TRANSFER_PENDING 9
#define TRANSFER_BUSY 10
#define INVALID_REQUEST 11
#define TRANSFER_CANCELLED 12
#define TRANSFER_DROPPED 13


typedef struct {
    u64 request_id;
    u32 hardware_status;
    u32 actual_length;
    u8 controller_index;
    u8 controller_type;
    int status_code;
    u32 endpoint_handle;
} usb_transfer_result;

extern const char *codes[];

enum usb_speed : u8 {
    USB_SPEED_UNKNOWN,
    USB_SPEED_LOW,
    USB_SPEED_FULL,
    USB_SPEED_HIGH,
    USB_SPEED_SUPER
};

typedef struct {
    int max;
    dma_ret *dma;
    u16 *error_code;
} dma_cache;


typedef struct {
    int max;
    dma_cache *cache;
} quar_dma;

typedef struct {
    u8 BmRequestType;
    u8 bRequest;
    u16 wValue;
    u16 wIndex;
    u16 wLength;
} usb_setup_packet;

typedef struct {
    bool found;
    bool needs_reinit;
    quar_dma cached;
    pci_address_t pci_address;
    pci_bar_t bar;
    u64 io_base;
    u8 class_code;
    u8 subclass;
    u8 prog_if;
    u8 index;
} usb_controller_t;

typedef struct {
    u8  bLength;
    u8  bDescriptorType;
    u16 bcdUSB;
    u8  bDeviceClass;
    u8  bDeviceSubClass;
    u8  bDeviceProtocol;
    u8  bMaxPacketSize0;
    u16 idVendor;
    u16 idProduct;
    u16 bcdDevice;
    u8  iManufacturer;
    u8  iProduct;
    u8  iSerialNumber;
    u8  bNumConfigurations;
} __attribute__((packed)) usb_device_descriptor;


typedef struct {
    u8  bLength;             // 0: 9
    u8  bDescriptorType;     // 1: 0x02
    u16 wTotalLength;        // 2: Total configuration tree length
    u8  bNumInterfaces;      // 4: Number of interfaces
    u8  bConfigurationValue; // 5: Value for SET_CONFIGURATION
    u8  iConfiguration;      // 6: String descriptor index
    u8  bmAttributes;        // 7: Configuration attributes
    u8  bMaxPower;           // 8: Maximum power consumption
} __attribute__((packed)) configuration_descriptor;

typedef struct {
    u8 bLength;
    u8 bDescriptorType;
    u8 bInterfaceNumber;
    u8 bAlternateSetting;
    u8 bNumEndpoints;
    u8 bInterfaceClass;
    u8 bInterfaceSubClass;
    u8 bInterfaceProtocol;
    u8 iInterface;
} __attribute__((packed)) usb_interface_descriptor;



typedef struct {
    u8  bLength;
    u8  bDescriptorType;
    u8  bEndpointAddress;
    u8  bmAttributes;
    u16 wMaxPacketSize;
    u8  bInterval;
} __attribute__((packed)) usb_endpoint_descriptor;

typedef struct {
    u8 bLength;
    u8 bDescriptorType;
    u8 bMaxBurst;
    u8 bmAttributes;
    u16 wBytesPerInterval;
} __attribute__((packed)) usb_ss_endpoint_companion_descriptor;

typedef struct {
    u8 address;
    u8 transfer_type;
    u16 max_packet_size;
    u8 interval;

    u8 data_toggle;

    u8 interface_number;
    u8 alternate_setting;
    usb_endpoint_descriptor descriptor;
    bool has_ss_companion;
    usb_ss_endpoint_companion_descriptor ss_companion;
} usb_endpoint;

typedef struct {
    usb_interface_descriptor descriptor;
    usb_endpoint *endpoints;
    u8 endpoint_count;
} usb_interface;



typedef struct {
    u8 port_number;
    u8 address;
    u8 speed;

    u16 vendor_id;
    u16 product_id;

    bool discovered;

    usb_controller_t *controller;
    usb_device_descriptor descriptor;
    configuration_descriptor config;
    usb_interface *interfaces;
    u16 usb_interface_count;
} usb_device;


typedef struct {
    u8 port_number;
    bool connected;
    int controller_type;
    u32 port_status;
    usb_device *device = nullptr;
    bool hotplug_pending = false;
    u8 root_port = 0;
    u8 hub_depth = 0;
    usb_speed downstream_speed = USB_SPEED_UNKNOWN;
    u8 translator_address = 0;
    u8 translator_port = 0;
} usb_port_descriptor;

// Pick the first boot-keyboard interrupt-IN endpoint in descriptor order.
// Return array indices, not bInterfaceNumber/bEndpointAddress.
inline bool usb_find_boot_keyboard(const usb_device &device, u8 &interface_index,
                                   u8 &endpoint_index) {
    if (!device.discovered || !device.interfaces) return false;
    for (u16 i = 0; i < device.usb_interface_count && i < 256; ++i) {
        const usb_interface &interface = device.interfaces[i];
        const auto &desc = interface.descriptor;
        if (desc.bInterfaceClass != 3 || desc.bInterfaceSubClass != 1 ||
            desc.bInterfaceProtocol != 1 || desc.bAlternateSetting != 0 ||
            !interface.endpoints) continue;
        for (u16 j = 0; j < interface.endpoint_count; ++j) {
            const usb_endpoint &endpoint = interface.endpoints[j];
            if (endpoint.transfer_type == 3 && (endpoint.address & IN) &&
                (endpoint.max_packet_size & 0x7ff) >= 8) {
                interface_index = (u8)i;
                endpoint_index = (u8)j;
                return true;
            }
        }
    }
    return false;
}

// Internal state of one endpoint's outstanding packet. Caller buffers
// are never retained: OUT is copied at submission, IN is copied at collection.
struct usb_async_request {
    usb_transfer_result result = {};
    void *endpoint = nullptr;
    void *dma_buffer = nullptr;
    u32 length = 0;
    u32 timeout = 0;
    u32 phase = 0;
    u32 saved_command = 0;
    u32 frame = 0;
    u32 retired = 0;
    u64 elapsed = 0;
    u64 phase_elapsed = 0;
    u32 previous_tick = 0;
    bool active = false;
    bool completed = false;
    bool in = false;
    bool cancel = false;
    // xHCI completion routing, independent of the synchronous EP0 waiter.
    u64 trb_physical = 0;
    u32 event[4] = {};
    u8 slot_id = 0;
    u8 endpoint_id = 0;
    bool event_received = false;
    u8 xhci_retries = 0;
};

// Called by the USB service worker (foreground, user-mode timer tick, or idle).
// Callbacks must not sleep. Data is valid
// only during the callback. One subscription per controller (subscription limit).
using usb_interrupt_callback = void (*)(void *, const usb_transfer_result &, const u8 *);

class usb_controller {
    protected:
        usb_irq_state irq;
        virtual void service_irq_events() {}
        static constexpr unsigned request_capacity = 32;
        usb_async_request requests[request_capacity] = {};
        // Legacy schedule edits may span polls. Never hold this while waiting
        // for device input; other endpoints keep their own request state.
        usb_async_request *schedule_editor = nullptr;
        bool acquire_schedule(usb_async_request &request);
        void release_schedule(usb_async_request &request);
        void advance_requests(TimerSource &timer);
        bool prepare_control(TimerSource &timer);
        usb_async_request *find_request(u64 id);

        usb_interrupt_callback interrupt_callback = nullptr;
        void *interrupt_context = nullptr;
        u32 interrupt_handle = 0;
        u32 interrupt_length = 0;
        u64 interrupt_request = 0;
        bool interrupt_stopping = false;
        bool interrupt_servicing = false;
        u8 interrupt_buffer[64] = {};
        unsigned async_api_busy = 0;
        u64 next_request_id = 0;
        virtual usb_transfer_result start_transfer(usb_async_request &async, u32 endpoint_handle,
            void *buffer, u32 length, TimerSource &timer) = 0;
        virtual void advance_transfer(usb_async_request &async, TimerSource &timer) = 0;
        bool transfer_expired(const usb_async_request &async, TimerSource &timer) const;
        bool phase_expired(const usb_async_request &async, TimerSource &timer, u32 milliseconds) const;
        void transfer_phase(usb_async_request &async, u32 phase);
        void transfer_complete(usb_async_request &async, int status);
        usb_transfer_result transfer_result(int status, u32 handle = 0) const;
        void scan_hubs(TimerSource &timer, int capacity);
        bool scan_hub(u8 port, TimerSource &timer, int capacity);
        virtual bool configure_hub(u8, u8, u8, TimerSource &) { return true; }
        virtual bool route_hub_child(u8, u8, u8) { return true; }
        bool downstream_root_connected(const usb_port_descriptor &port);
    public:
        // Called automatically after enumeration. Sources are masked in the ISR;
        // foreground service drains controller events and unmasks them again.
        bool usb_setup_irq();
        void usb_begin_irq_service();
        void usb_end_irq_service();
        bool usb_irq_ready() const { return irq.ready; }
        u64 usb_irq_count() const { return __atomic_load_n(&irq.count, __ATOMIC_RELAXED); }
        // Foreground-only registration; buffer storage belongs to this controller.
        bool usb_register_interrupt(u32 handle, u32 length,
            usb_interrupt_callback callback, void *context);
        // Detaches callback immediately; service until false before freeing controller.
        void usb_unregister_interrupt(TimerSource &timer);
        bool usb_interrupt_registered() const { return interrupt_callback || interrupt_request; }
        void usb_service_interrupts(TimerSource &timer);
        bool usb_transfer_pending() const {
            for (const auto &request : requests) if (request.active) return true;
            return false;
        }
        bool usb_port_transfer_pending(u8 port_index) const;
        // Progress all endpoints without collecting caller-owned results.
        void usb_service_transfers(TimerSource &timer);
        char vendor[5];
        usb_controller_t controller;
        u8 class_code;
        u8 subclass;
        u8 prog_if;
        u8 type;
        u8 controller_type;
        int status;
        usb_port_descriptor *ports = nullptr;
        int ports_count = 0;
        int downstream_port_count = 0;
        int device_port_count() const { return ports_count + downstream_port_count; }
        bool discover_controller(usb_controller_t *controller, u8 class_code, u8 subclass, u8 prog_if, const char *str);
        void MapController(usb_controller_t *controller, u8 type);
        void construct_controller(void);
        virtual void scan_ports(TimerSource &timer);
        usb_device get_device(u8 port, TimerSource &timer);
        virtual int controller_init(TimerSource &timer) = 0;
        virtual int enumrate_ports() = 0;
        virtual int reset_port(u8 port, TimerSource &timer) = 0;
        virtual int disable_port(u8 port, TimerSource &timer) = 0;
        virtual u32 root_port_status(u8) { return 0xffffffffu; }
        virtual void acknowledge_port_change(u8, u32) {}
        // Called after all requests on this port have left the controller schedule.
        virtual bool retire_port(u8, TimerSource &) { return false; }
        virtual usb_device_descriptor identify_device(u8 port, TimerSource &timer) = 0;
        virtual usb_device set_address(usb_device_descriptor &desc, TimerSource &timer, u8 port) = 0;
        virtual void *usb_send_packet(usb_setup_packet packet, u32 maxpacketsize, u64 length, u8 address, TimerSource &timer, u8 port) = 0;
        virtual int configure_endpoints(usb_device device, u16 bConfigurationValue, u32 maxpacketsize, u8 address, TimerSource &timer) = 0;
        // Foreground/service-context API; read/cancel progress hardware without
        // sleeping. timeout=0 means no packet deadline for async submissions.
        usb_transfer_result usb_submit_transfer(u32 endpoint_handle, const void *out_buffer,
            u32 length, TimerSource &timer, u32 timeout = 0);
        usb_transfer_result usb_read_transfer(u64 request_id, void *buffer,
            u32 capacity, TimerSource &timer);
        usb_transfer_result usb_cancel_transfer(u64 request_id, TimerSource &timer);
        virtual usb_transfer_result usb_transfer(u32 endpoint_address, void *buffer,
            u32 length, TimerSource &timer, u32 timeout);
        configuration_descriptor get_config(u8 address, TimerSource &timer, u32 maxpacketsize, u8 port);

};

typedef struct {
    u8 class_code;
    u8 subclass;
    u8 protocol;
    u8 port_index;
    u8 interface_index;
    u8 endpoint_bulk_in;
    u8 endpoint_bulk_out;
    usb_controller *controller;
} usb_programming_interface;


typedef struct {
    usb_programming_interface *interfaces;
    u16 interface_count;
} usb_interface_return;

// The indices refer to entries in interface.endpoints, not USB endpoint numbers.
// Only the default alternate setting is active during the boot-time scan.
inline bool usb_find_bulk_endpoints(const usb_interface &interface, u8 &bulk_in,
                                    u8 &bulk_out) {
    if (interface.descriptor.bAlternateSetting != 0 || !interface.endpoints)
        return false;

    bool found_in = false;
    bool found_out = false;
    u8 in_index = 0, out_index = 0;
    for (u16 i = 0; i < interface.endpoint_count; ++i) {
        const usb_endpoint &endpoint = interface.endpoints[i];
        if (endpoint.transfer_type != 2 || !endpoint.max_packet_size ||
            !(endpoint.address & 0x0f) || (endpoint.address & 0x70))
            continue;

        if (endpoint.address & IN) {
            if (!found_in) {
                in_index = (u8)i;
                found_in = true;
            }
        } else if (!found_out) {
            out_index = (u8)i;
            found_out = true;
        }
    }
    if (!found_in || !found_out)
        return false;
    bulk_in = in_index;
    bulk_out = out_index;
    return true;
}



class xhci_controller;
class ehci_controller;
class ohci_controller;
class uhci_controller;

class GlobalUSB {
    public: 
        u32 hotplug_previous_tick = 0;
        bool hotplug_clock_started = false;
        u8 class_code;
        u8 subclass;
        u8 prog_if;
        xhci_controller *xhci_controllers = nullptr;
        u8 xhci_count = 0;
        ehci_controller *ehci_controllers = nullptr;
        u8 ehci_count = 0;
        ohci_controller *ohci_controllers = nullptr;
        u8 ohci_count = 0;
        uhci_controller *uhci_controllers = nullptr;
        u8 uhci_count = 0;
        GlobalUSB();
        // Returns only active interfaces with both bulk directions; free interfaces with kfree().
        usb_interface_return find_interface(u8 class_code, u8 subclass, bool usepr, u8 protocol);
        void service_interrupts(TimerSource &timer);
        void service_keyboard_hotplug(TimerSource &timer);
        // Boot CPU only. Call after enumeration; USB/timer must outlive the worker.
        bool start_background_service(TimerSource &timer);
        
};


void usb_find_callback(const PCI_ret *device, void *context);
extern "C" void usb_keyboard_hotplug(void);
