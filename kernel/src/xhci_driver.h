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
    uintptr_t Base;

    bool init();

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
    volatile uint64_t* dcbaap() {
        return (volatile uint64_t*)(operational_base()
                                    + XHCI_OPREGOFF_DCBAAP);
    }

    // operational register
    volatile uint32_t* config() {
        return (volatile uint32_t*)(operational_base()
                                    + XHCI_OPREGOFF_CONFIG);
    }
};
