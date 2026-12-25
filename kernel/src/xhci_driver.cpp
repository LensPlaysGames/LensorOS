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

#include <memory.h>
#include <memory/api.h>
#include <xhci.h>
#include <xhci_driver.h>

#include <algorithm>
#include <print>

bool XHCIDriver::init() {
    // host controller reset

    // clear run/stop bit
    *usbcmd() &= ~XHCI_USBCMD_RUN;
    // wait for host controller halted bit to be set
    while ((*usbsts() & XHCI_USBSTS_HALTED) == 0) {
        asm volatile("" ::: "memory");
    }
    // actually perform the reset by asserting host controller reset
    *usbcmd() |= XHCI_USBCMD_RESET;
    // wait for reset bit to clear itself
    while ((*usbcmd() & XHCI_USBCMD_RESET) != 0) {
        asm volatile("" ::: "memory");
    }
    // wait until USBSTS.CNR (controller not ready) is clear (0)
    while ((*usbsts() & XHCI_USBSTS_NOT_READY) != 0) {
        asm volatile("" ::: "memory");
    }

    // RESET COMPLETE

    // Program the Max Device Slots Enabled (MaxSlotsEn) field in the CONFIG
    // register to enable the device slots that system software is going to
    // use.
    uint8_t hw_max_slots = hardware_max_slots();
    uint8_t max_slots_en = std::min(hw_max_slots, (uint8_t)32);
    // clear old MaxSlotsEn and set new one
    *config() = (*config() & ~0xffu) | max_slots_en;

    // Program the Device Context Base Address Array Pointer (DCBAAP) register
    // with a 64-bit address pointing to where the Device Context Base Address
    // Array is located
    auto dcbaa_base = Memory::request_memory(4096);
    memset((void*)dcbaa_base.address, 0, 4096);
    *dcbaap() = PhysicalAddress(dcbaa_base).address;

    // allocate scratchpad buffers
    auto max_scratchpad_buffer_count = max_scratchpad_buffers();
    // Allocate scratchpad base address array, if needed
    if (max_scratchpad_buffer_count) {
        auto scratchpad_address_array = Memory::request_memory(max_scratchpad_buffer_count * sizeof(uintptr_t));

        // DCBAA[0] = scratchpad base address array pointer
        ((uintptr_t*)dcbaa_base.address)[0] = PhysicalAddress(scratchpad_address_array).address;

        auto scratchpad_size = usz(1) << (__builtin_ctz(*pagesize() & 0xffff) + 12);
        std::print(
            "  {} scratchpads, {:#x} bytes each\n",
            max_scratchpad_buffer_count,
            scratchpad_size);

        auto* scratchpad_addresses = (uintptr_t*)scratchpad_address_array.address;

        // Populate scratchpad base address array
        for (
            usz scratchpad_buffer_index = 0;
            scratchpad_buffer_index < max_scratchpad_buffer_count;
            ++scratchpad_buffer_index) {
            auto scratchpad_buffer = Memory::request_memory(scratchpad_size);
            scratchpad_addresses[scratchpad_buffer_index] = PhysicalAddress(scratchpad_buffer).address;
        }

        // TODO: clean cache lines for scratchpad_addresses and dcbaa_base.address
        // before starting the controller.
    }

    // Define the Command Ring Dequeue Pointer by programming the Command Ring
    // Control Register with a 64-bit address pointing to the starting address
    // of the first TRB of the Command Ring.

    // Allocate 1 page (4096 bytes = 256 TRBs of 16 bytes each)
    constexpr usz trb_count = 256;
    constexpr usz command_ring_buffer_size = trb_count * sizeof(xhci_trb);
    auto command_ring_buffer = Memory::request_memory(command_ring_buffer_size);
    memset((void*)command_ring_buffer.address, 0, command_ring_buffer_size);

    auto* command_ring = (xhci_trb*)command_ring_buffer.address;
    uintptr_t command_ring_physical = PhysicalAddress(command_ring_buffer).address;

    // setup the link trb to loop the hardware back around to the first TRB
    command_ring[trb_count - 1] = xhci_trb{
        command_ring_physical,
        0,
        XHCI_TRB_TYPE_LINK | XHCI_TRB_TOGGLE_CYCLE | XHCI_TRB_CYCLE};

    *crcr() = (command_ring_physical & XHCI_CRCR_BASE) | XHCI_CRCR_RCS;

    // Initialize each active interrupter by:
    //
    // Defining the Event Ring
    // - Allocate and initialize the Event Ring Segment(s)
    // - Allocate the Event Ring Segment Table (ERST). Initialize ERST table
    //   entries to point to and to define the size (in TRBs) of the respective
    //   Event Ring Segment.
    // - Program the Interrupter Event Ring Segment Table Size (ERSTSZ) register
    //   with the number of segments described by the Event Ring Segment Table.
    // - Program the Interrupter Event Ring Dequeue Pointer (ERDP) register with
    //   the starting address of the first segment described by the Event Ring
    //   Segment Table.
    // - Program the Interrupter Event Ring Segment Table Base Address (ERSTBA)
    //   register with a 64-bit address pointer to where the Event Ring Segment
    //   Table is located.
    // - Note that writing the ERSTBA enables the Event Ring.
    //
    // Defining the interrupts
    // - Initializing the Interval field of the Interrupt Moderation register
    //   with the target interrupt moderation rate.
    // - Enable system bus interrupt generation by writing a 1 to the
    //   Interrupter Enable (INTE) flag of the USBCMD register.
    // - Enable the Interrupter by writing a 1 to the Interrupt Enable (IE)
    //   field of the Interrupter Management register.

    // Event Ring & ERST (Interrupter 0)
    constexpr usz event_ring_buffer_size = EVENT_RING_TRB_COUNT * sizeof(xhci_trb);
    auto event_ring_buffer = Memory::request_memory(event_ring_buffer_size);
    event_ring = (xhci_trb*)event_ring_buffer.address;
    memset(event_ring, 0, event_ring_buffer_size);
    uintptr_t event_ring_physical = PhysicalAddress(event_ring_buffer).address;

    auto erst_buffer = Memory::request_memory(64);  // Must be 64-byte aligned
    memset((void*)erst_buffer.address, 0, 64);
    auto* erst = (xhci_event_ring_segment_table_entry*)erst_buffer.address;
    uintptr_t erst_physical = PhysicalAddress(erst_buffer).address;

    erst[0] = {
        event_ring_physical,
        EVENT_RING_TRB_COUNT,
        0};

    // Program Interrupter 0 Runtime Registers (order matters!)
    *erstsz(0) = 1;
    *erdp(0) = event_ring_physical;  // EHB (bit 3) = 0
    *erstba(0) = erst_physical;      // Writing ERSTBA initializes internal hardware state

    // Enable Interrupter 0 (IE = bit 1), clear pending IP (bit 0 = 1)
    *iman(0) = XHCI_IMAN_IP | XHCI_IMAN_IE;

#ifdef aarch64
    // Flush caches + barrier before starting controller
    asm volatile("dsb sy" ::: "memory");
#endif  // aarch64

    // Write USBCMD.RUN = 1 to turn the host controller ON.
    // This operation allows the xHC to begin accepting doorbell references.
    *usbcmd() |= XHCI_USBCMD_INTERRUPTER_ENABLE | XHCI_USBCMD_RUN;
    while ((*usbsts() & XHCI_USBSTS_HALTED) != 0) {
        asm volatile("" ::: "memory");
    }

    // Now we need to listen for port status change events, and initialize
    // connected devices.
    // When the xHC detects a device attach, it shall set the Current Connect
    // Status (CCS) and Connect Status Change (CSC) flags to 1. If the
    // assertion of CSC results in a 0 to 1 transition of Port Status
    // Change Event Generation (PSCEG, section 4.19.2), the xHC shall generate
    // a Port Status Change Event.
    //
    // Upon receipt of a Port Status Change Event system software evaluates
    // the Port ID field to determine the port that generated the event.
    //
    // System software then reads the PORTSC register of the port that
    // generated the event.
    // If the event was due to an attach, CCS = 1. Detach: CCS = 0.
    //
    // A USB2 protocol port requires software to reset the port to advance the
    // port to the Enabled state and a USB device from the Powered state to
    // the Default state. After an attach event, the PED and PR flags shall be
    // 0 and the PLS field shall be 7 (Polling) in the PORTSC register.
    //
    // System software shall enable the port by resetting the port (writing a
    // 1 to the PORTSC PR bit) then waiting for a Port Status Change Event due
    // to the assertion of Port Reset Change (PRC) flag.
    //
    // The completion of the port reset shall cause the PORTSC register PRC
    // and PED flags to be set (1), the PR flag to be cleared (0), and the PLS
    // field to be U0 (0). If the assertion of PRC results in a 0 to 1
    // transition of PSCEG (4.19.2), the xHC shall generate a Port Status
    // Change Event as a result of the transition of PRC. The reset operation
    // sets the USB2 device into the Default state, preparing it for a
    // SET_ADDRESS request.
    //
    // After the port successfully reaches the Enabled state, system software
    // shall obtain a Device Slot for the newly attached device using an
    // Enable Slot Command.
    //
    // After successfully obtaining a Device Slot, system software shall
    // initialize the data structures associated with the slot.
    //
    // Once the slot related data structures are initialized, system software
    // shall use an Address Device Command to assign an address to the device
    // and enable its Default Control Endpoint.
    //
    // Now that the Default Control Endpoint is fully operational, system
    // software may read the complete USB Device Descriptor and possibly the
    // Configuration Descriptors so that it can hand the device off to the
    // appropriate Class Driver(s). To read the USB descriptors, software will
    // issue USB GET_DESCRIPTOR requests through the devices’ Default Control
    // Endpoint.
    //
    // The Class Driver may then configure the Device Slot using a Configure
    // Endpoint Command as described in section 4.3.5, and configure the USB
    // Device itself by issuing a USB SET_CONFIGURATION request through the
    // devices’ Default Control Endpoint. The successful completion of both
    // operations is required to advance the state of the USB device from
    // Address to Configured and xHC Device Slot from Addressed to Configured.

    std::print("[XHCI]: {} ports\n", hardware_max_ports());
    for (uint8_t port = 0; port < hardware_max_ports(); ++port) {
        volatile uint32_t* status_register = portsc(port);
        uint32_t status = *status_register;

        // Ensure Port Power (PP) is on if the controller supports per-port power switching
        if ((status & XHCI_PORTSC_PP) == 0) {
            *status_register = (status & ~XHCI_PORTSC_RW1C_MASK) | XHCI_PORTSC_PP;
            status = *status_register;
        }

        // Skip empty ports
        if ((status & XHCI_PORTSC_CCS) == 0) {
            std::print("  Port {} -- empty\n", port);
            continue;
        }

        // Clear any sticky Connect Status Change (CSC) without clobbering other RW1C bits
        if (status & XHCI_PORTSC_CSC) {
            *status_register = (status & ~XHCI_PORTSC_RW1C_MASK) | XHCI_PORTSC_CSC;
            status = *status_register;
        }

        // status & XHCI_PORTSC_PED == USB 3.0, otherwise USB 2.0

        // Send port reset
        *status_register = (status & ~XHCI_PORTSC_RW1C_MASK) | XHCI_PORTSC_PR;

        std::print("  Port {} -- reset\n", port);
    }

    return true;
}

void XHCIDriver::handle_irq() {
    // clear interrupt status bit (rw1c)
    *usbsts() = XHCI_USBSTS_EINT;

    // keep interrupts enabled, but clear the interrupt pending bit (rw1c)
    *iman(0) = XHCI_IMAN_IE | XHCI_IMAN_IP;

    // Process all pending event TRBs whose cycle bit matches our
    // `consumer_cycle_state`
    while (true) {
        // Make sure we read fresh DMA data written by the controller
        asm volatile("dsb ld" ::: "memory");

        const xhci_trb& event = event_ring[event_ring_index];
        uint8_t trb_cycle_bit = event.control & 1u;

        // If the TRB's cycle bit does not match our current Consumer Cycle State,
        // we have caught up to the controller and there are no more unread events.
        if (trb_cycle_bit != event_ring_consumer_cycle_state)
            break;

        uint32_t trb_type = (event.control >> 10) & 0x3fu;
        uint8_t completion_code = (event.status >> 24) & 0xffu;
        uint8_t slot_id = (event.control >> 24) & 0xffu;

        std::print(
            "[xHCI Event]: index={}, type={}, code={}, slot={}\n",
            event_ring_index,
            trb_type,
            completion_code,
            slot_id);

        // Advance dequeue pointer and toggle Consumer Cycle State on wrap
        ++event_ring_index;
        if (event_ring_index == EVENT_RING_TRB_COUNT) {
            event_ring_index = 0;
            event_ring_consumer_cycle_state ^= 1u;
        }
    }

    // Write the physical address of the NEXT unread event TRB, ORed with
    // XHCI_ERDP_EHB (Bit 3) to clear busy state
    uintptr_t next_trb_physical = event_ring_physical + (event_ring_index * sizeof(xhci_trb));
    *erdp(0) = next_trb_physical | XHCI_ERDP_EHB;

#ifdef aarch64
    asm volatile("dsb sy" ::: "memory");
#endif
}
