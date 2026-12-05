#include "uint_definitions.h"
#include "x86-64/memory/memory.h"
#include "x86-64/paging.h"
#include "drivers/display/vga.h"
#include "drivers/pci/pci.h"
#include "drivers/usb/usb.hpp"
#include "drivers/timers/timer.hpp"
#include "drivers/usb/uhci.hpp"
#include "drivers/usb/ohci.hpp"
#include "drivers/usb/ehci.hpp"
#include "drivers/usb/xhci.hpp"
#include "drivers/keyboard/hid.hpp"
#include "drivers/keyboard/keyboard.hpp"
#include "x86-64/memory/kmalloc.h"
#include "drivers/devices.hpp"


#define config_case 0x02
#define interface_case 0x04
#define endpoint_case 0x05


const char *codes[] = {
    "NO_DEVICE",
    "RESET_STILL_ASSERTED", 
    "RESET_FAILED",  
    "INVALID_PORT", 
    "CONTROLLER_HALTED",
    "COMPANION_REQUIRED",
    "PORT_BUSY",
    "OVER_CURRENT_CONDITION", 
    "OLD_FLAG_DID_NOT_CLEAR",
    "INVALID_STATUS" 
};


extern u64 timeradd;
extern u64 usb_addr;
extern GlobalKeyboard *globalkeyboard;

u64 keyboard_usb_address = 0;
bool keyboard_usb_found = false;

typedef struct {
    u8 class_code;
    u8 subclass;
    u8 prog_if;
    u8 count;
} USBCount;

u16 *segment = NULL;
u8 *bus = NULL;
u8 *Device = NULL;
u8 *function = NULL;

u8 Addr_count = 0;

void usb_count_controllers(const PCI_ret *device, void *context) {
    USBCount *Match = static_cast<USBCount *>(context);

    if (device->PCI_status != PCI_STATUS_SUCCESS)
        return;

    if (device->common.class_code != Match->class_code || 
        device->common.subclass !=  Match->subclass ||
        device->common.prog_if != Match->prog_if)
        return;

    Match->count++;
}

void usb_find_callback(const PCI_ret *device, void *context) {
    usb_controller_t *controller = static_cast<usb_controller_t *>(context);

    if (controller->found || device->PCI_status != PCI_STATUS_SUCCESS) 
        return;

    if (device->common.class_code != controller->class_code ||
        device->common.subclass != controller->subclass ||
        device->common.prog_if != controller->prog_if)
        return;

    for (u8 i = 0; i < Addr_count; i++) {
        if (device->Segment == segment[i] &&
            device->Bus == bus[i] && device->Device == Device[i] &&
            device->Function == function[i])
            return;

    }

    controller->pci_address = (pci_address_t) {
        .segment  = device->Segment,
        .bus      = device->Bus,
        .device   = device->Device,
        .function = device->Function,
    };

    controller->found = true;

}

u8 current_index = 0;

bool usb_controller::discover_controller(usb_controller_t *controller, u8 class_code, u8 subclass, u8 prog_if, const char *str) {
    *controller = {};

    controller->class_code = class_code;
    controller->subclass = subclass;
    controller->prog_if = prog_if;
    controller->cached.cache = NULL;
    controller->cached.max = 0;
    controller->index = current_index;

    current_index++;

    pci_enumerate(usb_find_callback, controller);

    if (!controller->found) 
        return false;
    

    printf("%s controller found at %u:%u:%u.%u\n", str,
        (unsigned int)controller->pci_address.segment,
        (unsigned int)controller->pci_address.bus,
        (unsigned int)controller->pci_address.device,
        (unsigned int)controller->pci_address.function);

    return true;
}


void usb_controller::MapController(usb_controller_t *controller, u8 type) {
    if (!controller || type > 1) // exit if the arguements are invalid
        return;

    PCI_ret device = pci_get_info(controller->pci_address);

    if (device.PCI_status != PCI_STATUS_SUCCESS)
        return;

    if (type == IO) {
        pci_bar_t bar = {0};
        if (pci_read_bar(controller->pci_address, 4, 0, &bar) != PCI_STATUS_SUCCESS)
            return;
        controller->io_base = (u16)bar.address;
        controller->bar = bar;
        return;
    }
    u8 header_type = device.common.header_type & 0x7F;
    u8 bar_count = 0;

    switch (header_type) {
        case 0x00:
            bar_count = 6;
            break;
        case 0x01:
            bar_count = 2;
            break;
        default:
            return;
    }

    for (u8 i = 0; i < bar_count; i++) {
        pci_bar_t bar = {0};

        if (pci_read_bar(controller->pci_address, i, 1, &bar) != 
        PCI_STATUS_SUCCESS) 
            continue;

        if (bar.type == MMIO) {
            u64 addr = bar.address; // pci_read_bar handles bar.address conversion for us
            u64 phys_start = addr & ~4095ULL; // align to 4K
            u64 offset = bar.address - phys_start; // calculate the offset
            u64 pages = (offset + bar.size + 4095) >> 12; // >> 12 == / 4096, calculate the number of pages to map
            create_mapping(phys_start+BASE, phys_start, pages, 0x13, KernelPML4); // map the MMIO address into the virtual i/o space
            flush_pages(phys_start+BASE, pages); // flush the mapped pages
            addr = addr + BASE; // pass the virtual address to controller->io_base instead of the physical one
            
            io_device io = {0};
            io.io = false;
            io.io_base = phys_start + BASE;
            io.pci = true;
            io.pci_address = controller->pci_address;
            io.size = pages << 12;
            io.type = DEVICE_TYPE_USB;
            io.vendor = vendor;
            increase_iodevices(io);

            controller->io_base = addr; // else, pass the physical IO address to controller->io_base
            controller->bar = bar; // save the pci bar to controller->bar          
            return;
        }
    }

    printf("USB: [BAR_ERROR] no matching bar for the %s controller\n", vendor);

}


configuration_descriptor usb_controller::get_config(u8 address, TimerSource &timer, u32 maxpacketsize, u8 port) {
    configuration_descriptor desc = {0};
    usb_setup_packet get_conf = {
        0x80,
        0x06,
        0x0200,
        0,
        9
    };

    void *buffer = usb_send_packet(get_conf, maxpacketsize, 9, address, timer, port);
    if (buffer == nullptr) {
        printf("USB: get_config error\n");
        return desc;
    }
    configuration_descriptor *config = (configuration_descriptor *)(u64)buffer;

    if (config->bLength == sizeof(configuration_descriptor) &&
        config->bDescriptorType == config_case &&
        config->wTotalLength >= sizeof(configuration_descriptor) &&
        config->wTotalLength <= 4096 &&
        config->bConfigurationValue != 0)
        desc = *config;
    else
        printf("USB: invalid configuration descriptor on port %u\n", port);
    kfree(buffer);
    return desc;
}


static inline u16 count_tree(u8 *tree, u16 max_length, u8 Case) {
    u16 count = 0;
    u16 offset = 0;

    while (offset < max_length) {
        if (max_length - offset < 2)
            return count;

        const u8 *entry = tree + offset;
        u8 length = entry[0];
        u8 type = entry[1];

        if (length < 2 || length > max_length - offset)
            return count;

        if (type == Case)
            count++;

        offset += length;
    }

    return count;
}

static inline bool fill_interfaces(u8 *tree, u16 max_length, usb_interface *interfaces, u16 interfaces_count) {
    u16 count = 0;
    u16 offset = 0;
    u16 i = 0;
    while (offset < max_length && i < interfaces_count) {
        if (max_length - offset < 2)
            return false;

        const u8 *entry = tree + offset;
        u8 length = entry[0];
        u8 type = entry[1];

        if (length < 2 || length > max_length - offset)
            return false;

        if (type == 0x04) {
            if (length < sizeof(usb_interface_descriptor))
                return false;
            memcpy(&interfaces[i].descriptor, entry, sizeof(usb_interface_descriptor));
            if (interfaces[i].descriptor.bNumEndpoints == 0) {
                interfaces[i].endpoints = nullptr;
                interfaces[i].endpoint_count = 0;
                offset += length;
                i++;
                continue;
            }


            interfaces[i].endpoints = new usb_endpoint[interfaces[i].descriptor.bNumEndpoints]{};
            if (!interfaces[i].endpoints)
                return false;
            interfaces[i].endpoint_count = interfaces[i].descriptor.bNumEndpoints;

            while (type != 0x05 && interfaces[i].endpoint_count) {
                offset += length;
                if (max_length - offset < 2)
                    return false;
                entry = tree + offset;
                length = entry[0];
                type = entry[1];
                if (length < 2 || length > max_length - offset)
                    return false;
                if (type == 0x04)
                    return false;
            }

            bool was_endpoint = false;
            for (u8 j = 0; j < interfaces[i].endpoint_count; j += was_endpoint) {
                if (type == 0x04)
                    return false;

                was_endpoint = (type == 0x05);

                if (type == 0x05) {
                    if (length < sizeof(usb_endpoint_descriptor))
                        return false;
                    memcpy(&interfaces[i].endpoints[j].descriptor, entry, sizeof(usb_endpoint_descriptor));

                    // SuperSpeed endpoint companions immediately follow their endpoint.
                    const u16 next_offset = offset + length;
                    if (max_length - next_offset >= 2 && tree[next_offset + 1] == 0x30) {
                        const u8 companion_length = tree[next_offset];
                        if (companion_length < sizeof(usb_ss_endpoint_companion_descriptor) ||
                            companion_length > max_length - next_offset)
                            return false;
                        memcpy(&interfaces[i].endpoints[j].ss_companion,
                               tree + next_offset,
                               sizeof(usb_ss_endpoint_companion_descriptor));
                        interfaces[i].endpoints[j].has_ss_companion = true;
                    }

                    interfaces[i].endpoints[j].address = interfaces[i].endpoints[j].descriptor.bEndpointAddress;
                    interfaces[i].endpoints[j].alternate_setting = interfaces[i].descriptor.bAlternateSetting;
                    interfaces[i].endpoints[j].data_toggle = 0;
                    interfaces[i].endpoints[j].interface_number = interfaces[i].descriptor.bInterfaceNumber;
                    interfaces[i].endpoints[j].interval = interfaces[i].endpoints[j].descriptor.bInterval;
                    interfaces[i].endpoints[j].max_packet_size = interfaces[i].endpoints[j].descriptor.wMaxPacketSize & 0x07ff;
                    interfaces[i].endpoints[j].transfer_type = interfaces[i].endpoints[j].descriptor.bmAttributes & 0x03;
                }

                offset += length;

                if (j + was_endpoint == interfaces[i].endpoint_count)
                    break;

                if (max_length - offset < 2)
                    return false;

                entry = tree + offset;
                length = entry[0];
                type = entry[1];

                if (length < 2 || length > max_length - offset)
                    return false;

            }
            i++;
            continue;
        }

        offset += length;
    }

    return i == interfaces_count;
}


usb_device usb_controller::get_device(u8 port, TimerSource &timer) {
    usb_device Device = {0};
    pci_address_t pci_address = controller.pci_address;
    u32 segment = (u32)pci_address.segment;
    u32 bus = (u32)pci_address.bus;
    u32 device = (u32)pci_address.device;
    u32 function = (u32)pci_address.function;

    int rests = port > ports_count ? RESET_SUCCESS : reset_port(port, timer);
    if (rests == COMPANION_REQUIRED) {
        ports[port - 1].connected = false;
        printf("%s at %u:%u:%u.%u: handed off port %u to companion controller\n",
               vendor, segment, bus, device, function, (u32)port);
        return Device;
    }
    if (rests != RESET_SUCCESS) {
        printf("%s at %u:%u:%u.%u: resetting port %b failed, error_code(%u): %s\n", vendor, 
            segment, 
            bus, 
            device, 
            function, port, rests,
            rests > 0 && rests <= INVALID_STATUS ? codes[rests-1] : "UNKNOWN");
        Device.discovered = false;
        return Device;
    }

    usb_device_descriptor desc = identify_device(port, timer);
    Device = set_address(desc, timer, port);
    if (!Device.discovered)
        return Device;

    Device.controller = &controller;
    Device.product_id = Device.descriptor.idProduct;
    Device.vendor_id = Device.descriptor.idVendor;
    Device.port_number = port;
    printf("USB.%s.%u:%u:%u.%u: device on port %u, vendor=0x%w product=0x%w\n",
           vendor, segment, bus, device, function, port,
           Device.descriptor.idVendor, Device.descriptor.idProduct);

    // PCI USB controller programming interface 0x30 identifies xHCI.
    const bool is_xhci = controller.class_code == 0x0c &&
                         controller.subclass == 0x03 &&
                         controller.prog_if == 0x30;
    const u32 ep0_mps = is_xhci && Device.descriptor.bMaxPacketSize0 == 9
                      ? 512u : (u32)Device.descriptor.bMaxPacketSize0;

    Device.config = get_config(Device.address, timer, ep0_mps, port);

    u16 total = Device.config.wTotalLength;

    if (total >= sizeof(configuration_descriptor)) {
        usb_setup_packet packet = {
            0x80,
            0x06,
            0x0200,
            0,
            total
        };

        u8 *tree = (u8 *)usb_send_packet(packet, ep0_mps, total, Device.address, timer, port);

        if (!tree) {
            printf("USB: tree failure\n");
            Device.discovered = false;
        } else {
            u16 interfaces_count = count_tree(tree, total, interface_case);

            if (interfaces_count == 0) {
                kfree(tree);
                Device.discovered = false;
                return Device;
            }

            Device.interfaces = new usb_interface[interfaces_count]{};
            Device.usb_interface_count = interfaces_count;

            bool result = Device.interfaces &&
                fill_interfaces(tree, total, Device.interfaces, Device.usb_interface_count);
            kfree(tree);
            if (!result) {
                printf("USB: fill interfaces error\n");
                if (Device.interfaces)
                    for (u16 i = 0; i < interfaces_count; ++i)
                        delete[] Device.interfaces[i].endpoints;
                delete[] Device.interfaces;
                Device.interfaces = nullptr;
                Device.usb_interface_count = 0;
                Device.discovered = false;
                return Device;
            }
            // xHCI must accept the endpoint contexts before the device request.
            if (is_xhci && configure_endpoints(Device, Device.config.bConfigurationValue,
                                               ep0_mps, Device.address, timer) != 0) {
                Device.discovered = false;
                return Device;
            }

            usb_setup_packet set_configuration = {
                0x00,
                0x09,
                Device.config.bConfigurationValue,
                0,
                0
            };

            u64 code = (u64)usb_send_packet(set_configuration, ep0_mps, 0,
                                            Device.address, timer, port);

            if (code != 1) {
                printf("USB: set_configuration error\n");
                Device.discovered = false;
                return Device;
            }

            if (!is_xhci && configure_endpoints(Device, Device.config.bConfigurationValue,
                                                ep0_mps, Device.address, timer) != 0)
                Device.discovered = false;
            if (!Device.discovered) return Device;
            for (u16 i = 0; i < Device.usb_interface_count; i++) {
                u8 iclass = Device.interfaces[i].descriptor.bInterfaceClass;
                u8 isubclass = Device.interfaces[i].descriptor.bInterfaceSubClass;
                u8 iprotocol = Device.interfaces[i].descriptor.bInterfaceProtocol;
                printf("USB.%s port %u interface %u: class=0x%b subclass=0x%b protocol=0x%b\n",
                       vendor, port, Device.interfaces[i].descriptor.bInterfaceNumber,
                       iclass, isubclass, iprotocol);

                if (iclass == 0x03 && isubclass == 0x01) {
                    if (iprotocol == 0x01) {
                        qemu_debug_printf("USB.%s.%u:%u:%u.%u: HID keyboard found at the device in port 0x%b, interface 0x%w\n", vendor,
                            segment, bus, device, function, port, i);
                        usb_interface_endpoint usb_dev = {0};
                        usb_dev.cap = "USB HID";
                        usb_dev.controller_address = pci_address;
                        usb_dev.port = port;
                        usb_dev.interface = i;
                        usb_dev.type = DEVICE_TYPE_KEYBOARD;
                        increase_usbdevices(usb_dev);
                    } else if (iprotocol == 0x02) {
                        qemu_debug_printf("USB.%s.%u:%u:%u.%u: HID mouse found at the device in port 0x%b, interface 0x%w\n", vendor,
                            segment, bus, device, function, port, i);
                        usb_interface_endpoint usb_dev = {0};
                        usb_dev.cap = "USB HID";
                        usb_dev.controller_address = pci_address;
                        usb_dev.port = port;
                        usb_dev.interface = i;
                        usb_dev.type = DEVICE_TYPE_MOUSE;
                        increase_usbdevices(usb_dev);
                    }

                } else if (iclass == 0x08) {
                    printf("USB.%s.%u:%u:%u.%u: USB Mass Storage device found at the device in port 0x%b, interface 0x%w\n", vendor,
                        segment, bus, device, function, port, i);
                    usb_interface_endpoint usb_dev = {0};
                    usb_dev.cap = "USB Mass Storage";
                    usb_dev.controller_address = pci_address;
                    usb_dev.port = port;
                    usb_dev.interface = i;
                    usb_dev.type = DEVICE_TYPE_DISK;
                    increase_usbdevices(usb_dev);
                }
            }
        }
    } else {
        Device.discovered = false;
    }


    // Publish only a fully configured device. Later interfaces/devices must not
    // silently replace a primary keyboard already selected during discovery.
    u8 keyboard_interface = 0, keyboard_endpoint = 0;
    if (!keyboard_usb_found && usb_find_boot_keyboard(Device, keyboard_interface, keyboard_endpoint)) {
        keyboard_usb_address = (u64(controller_type - 1) << 32) |
            (u64(controller.index) << 24) | (u64(port - 1) << 16) |
            (u64(keyboard_interface) << 8) | keyboard_endpoint;
        keyboard_usb_found = true;
        qemu_debug_printf("USB.%s: selected keyboard port %u interface %u endpoint 0x%b\n",
            vendor, (u32)port,
            (u32)Device.interfaces[keyboard_interface].descriptor.bInterfaceNumber,
            Device.interfaces[keyboard_interface].endpoints[keyboard_endpoint].address);
    }
    return Device;

}



bool usb_controller::downstream_root_connected(const usb_port_descriptor &port) {
    const u32 state = root_port_status(port.root_port);
    const u32 change = controller_type == xHCI ? (1u << 17) :
                       controller_type == OHCI ? (1u << 16) : (1u << 1);
    return state != 0xffffffffu && state != 0xffffu && (state & 1u) && !(state & change);
}

bool usb_controller::scan_hub(u8 port, TimerSource &timer, int capacity) {
    const auto &parent = ports[port - 1];
    const auto &hub = *parent.device;
    if (parent.hub_depth >= 5) return true;
    const bool superspeed = hub.speed == USB_SPEED_SUPER;
    const u16 packet_size = superspeed ? 512 : hub.descriptor.bMaxPacketSize0;
    auto request = [&](u8 type, u8 code, u16 value, u16 index, u16 length) {
        return usb_send_packet({type, code, value, index, length},
                               packet_size, length, hub.address, timer, port);
    };
    auto port_status = [&](u16 index, u32 &status) {
        auto *reply = (u8 *)request(0xa3, 0, 0, index, 4);
        if (!reply) return false;
        status = (u32)reply[0] | ((u32)reply[1] << 8) |
                 ((u32)reply[2] << 16) | ((u32)reply[3] << 24);
        kfree(reply);
        return true;
    };
    // USB hub class requests, following Linux drivers/usb/core/hub.c.
    constexpr u16 port_enable = 1, port_reset = 4, port_power = 8;
    constexpr u16 change_connection = 16, change_reset = 20;
    const u8 descriptor_type = superspeed ? 0x2a : 0x29;
    const u8 descriptor_length = superspeed ? 12 : 7;
    auto *descriptor = (u8 *)request(0xa0, GET_DESCRIPTOR,
                                    descriptor_type << 8, 0, descriptor_length);
    if (!descriptor) {
        printf("USB.%s: hub descriptor request failed on device %u\n", vendor, (u32)port);
        return true;
    }
    const u8 count = descriptor[2];
    const u8 characteristics = descriptor[3];
    const u32 power_delay = (u32)descriptor[5] * 2;
    const bool valid = descriptor[0] >= descriptor_length &&
                       descriptor[1] == descriptor_type && count &&
                       (!superspeed || count <= 15);
    kfree(descriptor);
    if (!valid || !configure_hub(port, count, (characteristics >> 5) & 3, timer))
        return true;
    if (superspeed && !request(0x20, 12, parent.hub_depth, 0, 0)) return true;

    // Ganged and individual power switching both use PORT_POWER requests.
    for (u16 index = 1; (characteristics & 3) < 2 && index <= count; ++index)
        if (!request(0x23, 3, port_power, index, 0)) return true;
    wait_ms(timer, power_delay > 100 ? power_delay : 100);

    for (u16 index = 1; index <= count && device_port_count() < capacity &&
         !controller.needs_reinit; ++index) {
        u32 status = 0;
        if (!port_status(index, status)) break;
        if (!(status & 1u) || (status & (1u << 3))) continue;
        if ((status & (1u << 16)) && !request(0x23, 1, change_connection, index, 0))
            break;
        wait_ms(timer, 100);
        if (!port_status(index, status)) break;
        if ((status & 0x10009u) != 1u) continue;

        if (!request(0x23, 3, port_reset, index, 0)) return false;
        bool ready = false;
        for (unsigned retry = 0; retry < 20; ++retry) {
            wait_ms(timer, 10);
            if (!port_status(index, status) || (status & 0x10009u) != 1u) break;
            if ((status & (1u << 20)) && (status & 0x12u) == 2u) {
                ready = request(0x23, 1, change_reset, index, 0) != nullptr;
                break;
            }
        }
        const u8 number = device_port_count() + 1;
        auto &child = ports[number - 1];
        if (ready) {
            wait_ms(timer, 10);
            ready = port_status(index, status) && (status & 0x1001bu) == 3u;
        }
        if (ready) {
            child.port_number = number;
            child.controller_type = controller_type;
            child.root_port = parent.root_port ? parent.root_port : port;
            child.hub_depth = parent.hub_depth + 1;
            child.downstream_speed = superspeed ? USB_SPEED_SUPER :
                (status & (1u << 10)) ? USB_SPEED_HIGH :
                (status & (1u << 9)) ? USB_SPEED_LOW : USB_SPEED_FULL;
            if (route_hub_child(number, port, (u8)index)) {
                ++downstream_port_count;
                // Reserve the device record before enumeration can publish it.
                child.device = new usb_device{};
                if (child.device) {
                    *child.device = get_device(number, timer);
                    child.connected = child.device->discovered;
                    if (child.connected) continue;
                    retire_port(number, timer);
                    for (u16 i = 0; i < child.device->usb_interface_count; ++i)
                        delete[] child.device->interfaces[i].endpoints;
                    delete[] child.device->interfaces;
                    child.device->interfaces = nullptr;
                    child.device->usb_interface_count = 0;
                }
            }
        }
        // A USB 2 device may still answer at address zero after a failed
        // enumeration. Disable its port before resetting another device.
        if (!superspeed && !request(0x23, 1, port_enable, index, 0)) return false;
    }
    return true;
}

void usb_controller::scan_hubs(TimerSource &timer, int capacity) {
    for (int i = 0; i < device_port_count() && device_port_count() < capacity &&
         !controller.needs_reinit; ++i) {
        const auto &port = ports[i];
        if (port.connected && port.device && port.device->descriptor.bDeviceClass == 9 &&
            !scan_hub(port.port_number, timer, capacity)) {
            printf("USB.%s: could not isolate a failed hub port on device %u\n",
                   vendor, (u32)port.port_number);
            break;
        }
    }
}

static void debounce_legacy_root_ports(usb_controller &host, TimerSource &timer) {
    constexpr unsigned sample_ms = 25;
    constexpr unsigned debounce_ms = 100;
    constexpr unsigned timeout_ms = 500;
    constexpr u32 connect = 1u << 0;
    constexpr u32 connect_change = 1u << 1;
    constexpr u32 ehci_owner = 1u << 13;
    unsigned stable_ms[15] = {}; // EHCI supports up to 15 root ports. UHCI has two.
    const bool ehci = host.controller_type == EHCI;

    // Controller reset, port power and companion routing can all change CCS
    // after the initial snapshot. Debounce all ports during the same wait.
    for (unsigned elapsed = 0; ; elapsed += sample_ms) {
        bool settled = true;
        for (int i = 0; i < host.ports_count; ++i) {
            auto &port = host.ports[i];
            const u32 status = host.root_port_status(port.port_number);
            const bool valid = status != 0xffffffffu && (ehci || status != 0xffffu);
            const bool changed = (status & connect_change) || ((status ^ port.port_status) & connect);
            port.port_status = status;
            if (!valid || !elapsed || changed)
                stable_ms[i] = 0;
            else if (stable_ms[i] < debounce_ms)
                stable_ms[i] += sample_ms;

            const bool stable = stable_ms[i] >= debounce_ms;
            port.connected = valid && stable && (status & connect) && !(ehci && (status & ehci_owner));
            settled = settled && (!valid || stable);
            if (valid)
                host.acknowledge_port_change(port.port_number, status);
        }
        if (settled || elapsed == timeout_ms)
            break;
        wait_ms(timer, sample_ms);
    }

    for (int i = 0; i < host.ports_count; ++i) {
        const auto &port = host.ports[i];
        printf("USB.%s: root port %u PORTSC=0x%ux%s\n", host.vendor, (u32)port.port_number,
               port.port_status, stable_ms[i] >= debounce_ms ? "" : " (unavailable or unstable)");
    }
}

void usb_controller::scan_ports(TimerSource &timer) {
    if (controller_type == EHCI || controller_type == UHCI)
        debounce_legacy_root_ports(*this, timer);

    for (int i = 0; i < ports_count; i++) {
        if (ports[i].connected) {
            usb_device enumerated = get_device(ports[i].port_number, timer);
            if (enumerated.discovered)
                ports[i].device = new usb_device(enumerated);
        }
    }
    // Start runtime connect detection with the enumeration changes acknowledged.
    for (int i = 0; i < ports_count; ++i) {
        const u32 status = root_port_status(ports[i].port_number);
        acknowledge_port_change(ports[i].port_number, status);
        ports[i].port_status = root_port_status(ports[i].port_number);
    }
    for (int i = 0; i < ports_count; ++i) {
        if (!ports[i].device || ports[i].device->descriptor.bDeviceClass != 9) continue;
        auto *expanded = new usb_port_descriptor[255]{};
        if (!expanded) break;
        for (int j = 0; j < ports_count; ++j) expanded[j] = ports[j];
        delete[] ports;
        ports = expanded;
        scan_hubs(timer, 255);
        break;
    }
}

void usb_controller::construct_controller() {

    // controller discovery
    bool dists = discover_controller(&controller, class_code, subclass, prog_if, vendor); // find the controller's pci_address
    if (!dists) {
        status = 1;
        return; // return if there was a discovery failure
    }
    MapController(&controller, type); // map the controller to the virtual MMIO space if needed


    // controller pci requirements
    if (pci_enable_device(controller.pci_address) != PCI_STATUS_SUCCESS) { // enable the pci device
        printf("%s: failed to enable pci device", vendor); // print a message if error
        status = 1;
        return; // abort if failure
    }

    if (pci_enable_bus_mastering(controller.pci_address) != PCI_STATUS_SUCCESS) { // enable pci bus mastering
        printf("%s: failed to enable bus mastering", vendor); // print a message if error
        status = 1;
        return; // abort if failure
    }

    
    Timer *timer = reinterpret_cast<Timer *>(timeradd); // get a pointer to the global timer class
    status = controller_init(*timer->Src);

    if (!status) {
        ports_count = enumrate_ports();
        if (ports_count > 0)
            scan_ports(*timer->Src);
        else
            printf("%s: port enumeration failed (%d)\n", vendor, ports_count);
        
    }

    if (!status) usb_setup_irq();

    segment[Addr_count] = controller.pci_address.segment;
    bus[Addr_count] = controller.pci_address.bus;
    Device[Addr_count] = controller.pci_address.device;
    function[Addr_count] = controller.pci_address.function;

    Addr_count++;
}



GlobalUSB::GlobalUSB() {
    class_code = 0x0C;
    subclass = 0x03;
    
    // EHCI must release full/low-speed ports before its UHCI/OHCI companions
    // take their boot-time port snapshots.
    const u8 controller_order[] = {0x20, 0x00, 0x10, 0x30};
    for (u8 i = 0; i < sizeof(controller_order); ++i) {
        prog_if = controller_order[i];
        USBCount Match = {
            class_code, subclass, prog_if, 0
        };

        pci_enumerate(usb_count_controllers, &Match);

        if (Match.count == 0)
            continue;

        segment = new u16[Match.count];
        bus = new u8[Match.count];
        Device = new u8[Match.count];
        function = new u8[Match.count];

        Addr_count = 0;
        current_index = 0;

        switch (prog_if) {
            case 0x00:
                uhci_controllers = new uhci_controller[Match.count];
                uhci_count = Match.count;
                break;

            case 0x10:
                ohci_controllers = new ohci_controller[Match.count];
                ohci_count = Match.count;
                break;

            case 0x20:
                ehci_controllers = new ehci_controller[Match.count];
                ehci_count = Match.count;
                break;

            case 0x30:
                xhci_controllers = new xhci_controller[Match.count];
                xhci_count = Match.count;
                break;
        }

        delete[] segment;
        delete[] bus;
        delete[] Device;
        delete[] function;
    }
}

static void service_controller(usb_controller &controller, TimerSource &timer) {
    if (controller.status) return;
    controller.usb_begin_irq_service();
    controller.usb_service_interrupts(timer);
    controller.usb_end_irq_service();
}

void GlobalUSB::service_interrupts(TimerSource &timer) {
    for (u32 i = 0; i < uhci_count; ++i) service_controller(uhci_controllers[i], timer);
    for (u32 i = 0; i < ohci_count; ++i) service_controller(ohci_controllers[i], timer);
    for (u32 i = 0; i < ehci_count; ++i) service_controller(ehci_controllers[i], timer);
    for (u32 i = 0; i < xhci_count; ++i) service_controller(xhci_controllers[i], timer);

    // Apply completed reports, including key releases, before generating repeats.
    if (globalkeyboard && globalkeyboard->keyboards[1]) {
        auto &keyboard = *static_cast<HIDK *>(globalkeyboard->keyboards[1]);
        if (keyboard.ready) keyboard.poll_repeat();
    }
}

static void release_usb_device(usb_device *device) {
    if (!device) return;
    if (device->interfaces) {
        for (u16 i = 0; i < device->usb_interface_count; ++i)
            delete[] device->interfaces[i].endpoints;
        delete[] device->interfaces;
    }
    kfree(device);
}

static bool is_selected_keyboard_port(const usb_controller &controller, u8 port_index) {
    return keyboard_usb_found &&
        (u8)(keyboard_usb_address >> 32) == controller.controller_type - 1 &&
        (u8)(keyboard_usb_address >> 24) == controller.controller.index &&
        (u8)(keyboard_usb_address >> 16) == port_index;
}

static void service_keyboard_port(usb_controller &controller, u8 index,
                                  HIDK &keyboard, TimerSource &timer) {
    usb_port_descriptor &port = controller.ports[index];
    const u8 number = port.port_number;
    const u32 status = controller.root_port_status(number);
    if (status == 0xffffffffu ||
        (controller.controller_type == UHCI && status == 0xffffu)) return;
    const bool live = (status & 1u) != 0;
    const u32 connect_change = controller.controller_type == xHCI ? (1u << 17) :
                               controller.controller_type == OHCI ? (1u << 16) : (1u << 1);
    if ((status & connect_change) || live != port.connected) {
        port.hotplug_pending = true;
        for (int i = controller.ports_count; i < controller.device_port_count(); ++i)
            if (controller.ports[i].root_port == number)
                controller.ports[i].connected = false;
    }
    controller.acknowledge_port_change(number, status);
    port.port_status = controller.root_port_status(number);
    if (!port.hotplug_pending) return;

    const bool selected = is_selected_keyboard_port(controller, index);
    if (port.device && !selected) {
        u8 iface = 0, endpoint = 0;
        const bool boot_keyboard = usb_find_boot_keyboard(*port.device, iface, endpoint);
        if (boot_keyboard && !live && !controller.usb_port_transfer_pending(index) &&
            controller.retire_port(number, timer)) {
            release_usb_device(port.device);
            port.device = nullptr;
        } else if (boot_keyboard && live && !keyboard_usb_found) {
            keyboard_usb_address = (u64(controller.controller_type - 1) << 32) |
                (u64(controller.controller.index) << 24) |
                (u64(index) << 16) | (u64(iface) << 8) | endpoint;
            keyboard_usb_found = true;
            port.hotplug_pending = false;
            keyboard.init();
            qemu_debug_printf("USB.%s: keyboard on port %u %s\n", controller.vendor,
                   (u32)number, keyboard.ready ? "ready" : "enumerated without input");
        }
        // Other device classes may have active clients; leave their state owned.
        port.connected = live;
        port.hotplug_pending = false;
        return;
    }
    if (selected && keyboard.ready) {
        keyboard.ready = false;
        keyboard.process_report({});
        controller.usb_unregister_interrupt(timer);
    }
    if (controller.usb_port_transfer_pending(index) ||
        (selected && controller.usb_interrupt_registered())) {
        controller.usb_service_interrupts(timer);
        return;
    }
    if (!controller.retire_port(number, timer)) return;
    if (port.device) {
        release_usb_device(port.device);
        port.device = nullptr;
    }
    if (selected) {
        keyboard_usb_found = false;
        keyboard_usb_address = 0;
    }
    port.connected = false;
    if (!live) {
        port.hotplug_pending = false;
        qemu_debug_printf("USB.%s: keyboard removed from port %u\n", controller.vendor, (u32)number);
        return;
    }

    // Enumeration and SET_PROTOCOL may wait for commands. This worker is
    // invoked only from the foreground keyboard wait path, never a timer ISR.
    wait_ms(timer, 100);
    const u32 settled = controller.root_port_status(number);
    if (!(settled & 1u)) {
        port.hotplug_pending = false;
        return;
    }
    controller.acknowledge_port_change(number, settled);
    port.connected = true;
    usb_device discovered = controller.get_device(number, timer);
    u8 interface_index = 0, endpoint_index = 0;
    if (!usb_find_boot_keyboard(discovered, interface_index, endpoint_index)) {
        if (discovered.address || discovered.interfaces) {
            port.device = new usb_device(discovered);
            if (port.device) {
                if (!controller.retire_port(number, timer)) return;
                release_usb_device(port.device);
                port.device = nullptr;
            }
        } else {
            controller.retire_port(number, timer);
        }
        port.hotplug_pending = false;
        return;
    }
    port.device = new usb_device(discovered);
    if (!port.device) {
        controller.retire_port(number, timer);
        port.hotplug_pending = false;
        return;
    }
    // get_device selects the first boot keyboard while keyboard_usb_found is clear.
    port.hotplug_pending = false;
    if (is_selected_keyboard_port(controller, index)) {
        keyboard.init();
        qemu_debug_printf("USB.%s: keyboard on port %u %s\n", controller.vendor,
               (u32)number, keyboard.ready ? "ready" : "enumerated without input");
    }
}

void GlobalUSB::service_keyboard_hotplug(TimerSource &timer) {
    if (!globalkeyboard || !globalkeyboard->keyboards[1]) return;
    const u32 now = (u32)timer.read() & 0xffffffu;
    const u32 interval = (u32)(timer.read_freq() / 100u);
    const u32 period = interval ? interval : 1u;
    if (hotplug_clock_started &&
        ((now - hotplug_previous_tick) & 0xffffffu) < period) {
        bool pending = false;
        auto check = [&](usb_controller &controller) {
            for (int i = 0; controller.ports && i < controller.device_port_count(); ++i)
                if (controller.ports[i].hotplug_pending) pending = true;
        };
        for (u8 i = 0; i < uhci_count; ++i) check(uhci_controllers[i]);
        for (u8 i = 0; i < ohci_count; ++i) check(ohci_controllers[i]);
        for (u8 i = 0; i < ehci_count; ++i) check(ehci_controllers[i]);
        for (u8 i = 0; i < xhci_count; ++i) check(xhci_controllers[i]);
        if (!pending) return;
    }
    hotplug_previous_tick = now;
    hotplug_clock_started = true;
    HIDK &keyboard = *static_cast<HIDK *>(globalkeyboard->keyboards[1]);
    usb_controller *processed_controller = nullptr;
    u8 processed_port = 0;
    // Retire the selected keyboard before considering a keyboard on another
    // port, so get_device may publish a new selected address.
    if (keyboard_usb_found) {
        const u8 type = (u8)(keyboard_usb_address >> 32);
        const u8 index = (u8)(keyboard_usb_address >> 24);
        const u8 port = (u8)(keyboard_usb_address >> 16);
        usb_controller *selected = nullptr;
        if (type == 0 && index < uhci_count) selected = &uhci_controllers[index];
        if (type == 1 && index < ohci_count) selected = &ohci_controllers[index];
        if (type == 2 && index < ehci_count) selected = &ehci_controllers[index];
        if (type == 3 && index < xhci_count) selected = &xhci_controllers[index];
        if (selected && selected->ports && port < selected->ports_count &&
            !selected->controller.needs_reinit) {
            service_keyboard_port(*selected, port, keyboard, timer);
            processed_controller = selected;
            processed_port = port;
        } else if (selected && selected->ports && port < selected->device_port_count()) {
            const auto &device_port = selected->ports[port];
            if (!device_port.connected || device_port.hotplug_pending ||
                selected->controller.needs_reinit) {
                keyboard.ready = false;
                keyboard.process_report({});
                selected->usb_unregister_interrupt(timer);
                keyboard_usb_found = false;
                keyboard_usb_address = 0;
            }
        }
    }
    auto service = [&](usb_controller &controller) {
        if (controller.status || !controller.ports || controller.controller.needs_reinit)
            return;
        for (u8 i = 0; i < controller.ports_count; ++i) {
            if (&controller == processed_controller && i == processed_port) continue;
            service_keyboard_port(controller, i, keyboard, timer);
        }
    };
    for (u8 i = 0; i < uhci_count; ++i) service(uhci_controllers[i]);
    for (u8 i = 0; i < ohci_count; ++i) service(ohci_controllers[i]);
    for (u8 i = 0; i < ehci_count; ++i) service(ehci_controllers[i]);
    for (u8 i = 0; i < xhci_count; ++i) service(xhci_controllers[i]);
}

extern "C" void usb_keyboard_hotplug(void) {
    if (!usb_addr || !timeradd) return;
    auto *usb = reinterpret_cast<GlobalUSB *>(usb_addr);
    auto *timer = reinterpret_cast<Timer *>(timeradd);
    if (timer->Src) usb->service_keyboard_hotplug(*timer->Src);
}


static bool append_interface(usb_interface_return &results,
                             const usb_programming_interface &match) {
    if (results.interface_count == 0xffff)
        return false;

    const u64 old_size = sizeof(match) * results.interface_count;
    const u64 new_size = old_size + sizeof(match);
    auto *grown = (usb_programming_interface *)krealloc(results.interfaces,
                                                         old_size, new_size);
    if (!grown)
        return false;

    results.interfaces = grown;
    results.interfaces[results.interface_count++] = match;
    return true;
}

static bool collect_interfaces(usb_controller &controller, u8 class_code,
                               u8 subclass, bool usepr, u8 protocol,
                               usb_interface_return &results) {
    if (controller.status || !controller.ports || controller.ports_count <= 0)
        return true;

    for (int port_index = 0; port_index < controller.device_port_count(); ++port_index) {
        const usb_port_descriptor &port = controller.ports[port_index];
        if (!port.connected || !port.device || !port.device->discovered ||
            !port.device->interfaces)
            continue;

        const usb_device &device = *port.device;
        // Transfer handles reserve one byte for the interface array index.
        for (u16 interface_index = 0;
             interface_index < device.usb_interface_count && interface_index < 256;
             ++interface_index) {
            const usb_interface &current = device.interfaces[interface_index];
            const usb_interface_descriptor &desc = current.descriptor;
            if (desc.bInterfaceClass != class_code ||
                desc.bInterfaceSubClass != subclass ||
                (usepr && desc.bInterfaceProtocol != protocol))
                continue;

            u8 bulk_in = 0, bulk_out = 0;
            if (!usb_find_bulk_endpoints(current, bulk_in, bulk_out))
                continue;

            usb_programming_interface match = {};
            match.class_code = desc.bInterfaceClass;
            match.subclass = desc.bInterfaceSubClass;
            match.protocol = desc.bInterfaceProtocol;
            match.port_index = (u8)port_index;
            match.interface_index = (u8)interface_index;
            match.endpoint_bulk_in = bulk_in;
            match.endpoint_bulk_out = bulk_out;
            match.controller = &controller;
            if (!append_interface(results, match))
                return false;
        }
    }
    return true;
}

usb_interface_return GlobalUSB::find_interface(u8 class_code, u8 subclass,
                                                bool usepr, u8 protocol) {
    usb_interface_return results = {};
    for (u8 i = 0; i < uhci_count; ++i)
        if (!collect_interfaces(uhci_controllers[i], class_code, subclass,
                                usepr, protocol, results))
            goto allocation_failure;
    for (u8 i = 0; i < ohci_count; ++i)
        if (!collect_interfaces(ohci_controllers[i], class_code, subclass,
                                usepr, protocol, results))
            goto allocation_failure;
    for (u8 i = 0; i < ehci_count; ++i)
        if (!collect_interfaces(ehci_controllers[i], class_code, subclass,
                                usepr, protocol, results))
            goto allocation_failure;
    for (u8 i = 0; i < xhci_count; ++i)
        if (!collect_interfaces(xhci_controllers[i], class_code, subclass,
                                usepr, protocol, results))
            goto allocation_failure;
    return results;

allocation_failure:
    kfree(results.interfaces);
    return {};
}
