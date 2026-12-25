/* Copyright 2022, Contributors To LensorOS.
 * All rights reserved.
 *
 * This file is part of LensorOS.
 *
 * LensorOS is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * LensorOS is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with LensorOS. If not, see <https://www.gnu.org/licenses/>
 */

#include <stdint.h>
#include <xhci.h>

struct XHCIDriver {
    static constexpr uint EVENT_RING_TRB_COUNT = 256;

    uintptr_t Base;

    uintptr_t event_ring_physical{};
    xhci_trb* event_ring{};
    uint event_ring_index{};
    // In accordance with the xHCI specification (Section 4.9.4), when system
    // software writes to the ERSTBA register to initialize the Event Ring,
    // the host controller automatically sets its internal Producer Cycle
    // State (PCS) to 1. We match that here.
    bool event_ring_consumer_cycle_state{true};

    bool init();

    void handle_irq();

    // capability register
    volatile uint8_t* caplength() {
        return (volatile uint8_t*)(Base + XHCI_CAPREGOFF_CAPLENGTH);
    }

    // capability register
    volatile uint32_t* hcsparams1() {
        return (volatile uint32_t*)(Base + XHCI_CAPREGOFF_HCSPARAMS1);
    }

    // capability register
    volatile uint32_t* hcsparams2() {
        return (volatile uint32_t*)(Base
                                    + XHCI_CAPREGOFF_HCSPARAMS2);
    }

    uint8_t hardware_max_ports() {
        return (*hcsparams1() >> 24) & 0xffu;
    }

    uint8_t hardware_max_slots() {
        return *hcsparams1() & 0xff;
    }

    uint16_t max_scratchpad_buffers() {
        auto hcsparams2_value = *hcsparams2();
        return (((hcsparams2_value >> 21) & 0x1f) << 5)
               | ((hcsparams2_value >> 27) & 0x1f);
    }

    uintptr_t operational_base() {
        return Base + *caplength();
    }

    // capability register
    volatile uint32_t* rtsoff() {
        return (volatile uint32_t*)(Base + XHCI_CAPREGOFF_RTSOFF);
    }

    uintptr_t runtime_base() {
        return Base + (*rtsoff() & ~0x1fu);
    }

    // operational register
    volatile uint32_t* usbcmd() {
        return (volatile uint32_t*)(operational_base()
                                    + XHCI_OPREGOFF_USBCMD);
    }

    // operational register
    volatile uint32_t* usbsts() {
        return (volatile uint32_t*)(operational_base()
                                    + XHCI_OPREGOFF_USBSTS);
    }

    // operational register
    volatile uint32_t* pagesize() {
        return (volatile uint32_t*)(operational_base()
                                    + XHCI_OPREGOFF_PAGESIZE);
    }

    // operational register
    volatile uint64_t* crcr() {
        return (volatile uint64_t*)(operational_base()
                                    + XHCI_OPREGOFF_CRCR);
    }

    // operational register
    volatile uint64_t* dcbaap() {
        return (volatile uint64_t*)(operational_base()
                                    + XHCI_OPREGOFF_DCBAAP);
    }

    // operational register
    volatile uint32_t* config() {
        return (volatile uint32_t*)(operational_base()
                                    + XHCI_OPREGOFF_CONFIG);
    }

    // PORTSC register for 0-based port index `port`
    volatile uint32_t* portsc(size_t port) {
        return (volatile uint32_t*)(operational_base()
                                    + 0x400u
                                    + (0x10u * port)
                                    + XHCI_PORTREGOFF_STATUS_CONTROL);
    }

    // runtime register (interrupter n)
    volatile uint32_t* iman(size_t n = 0) {
        return (volatile uint32_t*)(runtime_base()
                                    + XHCI_RTREGOFF_IMAN(n));
    }

    // runtime register (interrupter n)
    volatile uint32_t* imod(size_t n = 0) {
        return (volatile uint32_t*)(runtime_base()
                                    + XHCI_RTREGOFF_IMOD(n));
    }

    // runtime register (interrupter n)
    volatile uint32_t* erstsz(size_t n = 0) {
        return (volatile uint32_t*)(runtime_base()
                                    + XHCI_RTREGOFF_ERSTSZ(n));
    }

    // runtime register (interrupter n)
    volatile uint64_t* erstba(size_t n = 0) {
        return (volatile uint64_t*)(runtime_base()
                                    + XHCI_RTREGOFF_ERSTBA(n));
    }

    // runtime register (interrupter n)
    volatile uint64_t* erdp(size_t n = 0) {
        return (volatile uint64_t*)(runtime_base()
                                    + XHCI_RTREGOFF_ERDP(n));
    }
};
