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
 * along with LensorOS. If not, see <https://www.gnu.org/licenses
 */

#include <acpi.h>
#include <devices/devices.h>
#include <memory/api.h>
#include <memory/paging.h>
#include <pci.h>
#include <system.h>

// Uncomment the following directive for extra debug information output.
#define DEBUG_PCI

#ifdef DEBUG_PCI
#define DBGMSG(...) std::print(__VA_ARGS__)
#else
#define DBGMSG(...)
#endif

namespace PCI {
u64 get_bar_size(PCIHeader0* PCIHeader) {
    /* Discover the size of a BAR region using a hardware protocol: write
     * all-1s (0xFFFFFFFF) to the BAR register, read
     * the value back, mask off the type bits, and invert. The result is the
     * size minus one. This is called BAR sizing.
     */
    const auto BAR0 = PCIHeader->BAR0;
    const auto BAR1 = PCIHeader->BAR1;
    const auto is64 = bar_is64(BAR0);

    volatile_write(&PCIHeader->BAR0, 0xffffffff);
    if (is64)
        volatile_write(&PCIHeader->BAR1, 0xffffffff);

    const uint32_t bar0_size = volatile_read(&PCIHeader->BAR0);
    // clear bottom four bits
    usz bar_size = bar0_size & ~usz(0xf);
    // We do this no matter the 64-bit-ness of the BAR, so that when we flip
    // bits and everything at the end it still works.
    uint32_t bar1_size = 0xffffffff;
    if (is64)
        bar1_size = volatile_read(&PCIHeader->BAR1);
    bar_size |= usz(bar1_size) << 32;

    // Calculate the size: invert the bits and add one.
    bar_size = (~bar_size) + 1;

    // Restore original values to config registers...
    volatile_write(&PCIHeader->BAR0, BAR0);
    if (is64)
        volatile_write(&PCIHeader->BAR1, BAR1);

    return bar_size;
}

void print_device_header(PCIDeviceHeader* pci) {
    if (pci == nullptr)
        return;

    std::print(
        "[PCI]: Device Header at {}\n"
        "  Vendor ID:        {}\n"
        "  Device ID:        {}\n"
        "  Command:          {}\n"
        "  Status:           {}\n"
        "  Revision ID:      {}\n"
        "  ProgIF:           {}\n"
        "  Subclass:         {}\n"
        "  Class:            {}\n"
        "  Cache Line Size:  {}\n"
        "  Latency Timer:    {}\n"
        "  Header Type:      {}\n"
        "  BIST:             {}\n",
        (void*)pci,
        pci->VendorID,
        pci->DeviceID,
        pci->Command,
        pci->Status,
        pci->RevisionID,
        pci->ProgIF,
        pci->Subclass,
        pci->Class,
        pci->CacheLineSize,
        pci->LatencyTimer,
        pci->HeaderType,
        pci->BIST);
}

void enumerate_function(uintptr_t deviceAddress, uintptr_t functionNumber) {
    uintptr_t offset = functionNumber << 12;
    uintptr_t functionAddress = deviceAddress + offset;
    const auto handle = Memory::active_memory_space();
    Memory::map_region_mmio(
        handle,
        VirtualAddress(functionAddress),
        Memory::TO_FRAME_POINTER(PhysicalKernelAddress(functionAddress)),
        PAGE_SIZE);
    auto* pciDevHdr = reinterpret_cast<PCIDeviceHeader*>(functionAddress);
    if (pciDevHdr->DeviceID == 0x0000 || pciDevHdr->DeviceID == 0xffff) {
        Memory::unmap_region(
            handle,
            VirtualAddress(functionAddress),
            PAGE_SIZE);
        return;
    }

    // Cache human readable information with device in device tree.
    DBGMSG(
        "\n"
        "      Function at {}: {} / {} / {} / {} / {}\n"
        "\n",
        (void*)functionAddress,
        get_vendor_name(pciDevHdr->VendorID),
        get_device_name(pciDevHdr->VendorID, pciDevHdr->DeviceID),
        DeviceClasses[pciDevHdr->Class],
        get_subclass_name(pciDevHdr->Class, pciDevHdr->Subclass),
        get_prog_if_name(pciDevHdr->Class, pciDevHdr->Subclass, pciDevHdr->ProgIF));

    // Class 0x01 = Mass Storage Controller
    if (pciDevHdr->Class == 0x01) {
        // Subclass 0x06 = Serial ATA
        if (pciDevHdr->Subclass == 0x06) {
            // ProgIF 0x01 = AHCI 1.0 Device
            if (pciDevHdr->ProgIF == 0x01) {
                std::print("[PCI]: Found AHCI 1.0 SATA Controller at {}\n", (void*)pciDevHdr);
                SYSTEM->create_device<Devices::AHCIController>(reinterpret_cast<PCIHeader0*>(pciDevHdr));
            }
        }
    }
    // Class 0x02 == Network Controller
    else if (pciDevHdr->Class == 0x02) {
        // Subclass 0x00 == Ethernet Controller
        if (pciDevHdr->Subclass == 0x00) {
            // Device ID 100e == E1000 Network Card
            if (pciDevHdr->DeviceID == 0x100e) {
                std::print("[PCI]: Found e1000 network controller at {}\n", (void*)pciDevHdr);
                SYSTEM->create_device<Devices::E1000Device>(
                    reinterpret_cast<PCIHeader0*>(pciDevHdr));
            }
        }
    }
    // Class 0x04 == Multimedia Device
    else if (pciDevHdr->Class == 0x04) {
        // Subclass 0x03 == Audio Device
        if (pciDevHdr->Subclass == 0x03) {
            // ProgIF 0x00 == HDA Compatible
            if (pciDevHdr->ProgIF == 0x00) {
                SYSTEM->create_device<Devices::HDADevice>(
                    reinterpret_cast<PCIHeader0*>(pciDevHdr));
            }
        }
    }
    // Class 0x0c == Serial Bus Controller
    else if (pciDevHdr->Class == 0x0c) {
        // Subclass 0x03 == USB Controller
        if (pciDevHdr->Subclass == 0x03) {
            // ProgIF 0x10 == USB1 (UHCI) Compatible
            // ProgIF 0x10 == USB1 (OHCI) Compatible
            // ProgIF 0x20 == USB2 (EHCI) Compatible
            // ProgIF 0x30 == USB3 (xHCI) Compatible
            if (pciDevHdr->ProgIF == 0x30) {
                SYSTEM->create_device<Devices::XHCIDevice>(
                    reinterpret_cast<PCIHeader0*>(pciDevHdr));
            }
        }
    }
}

void enumerate_device(uintptr_t busAddress, uintptr_t deviceNumber) {
    uintptr_t offset = deviceNumber << 15;
    uintptr_t deviceAddress = busAddress + offset;
    const auto handle = Memory::active_memory_space();
    Memory::map_region_mmio(
        handle,
        PhysicalKernelAddress(deviceAddress),
        Memory::TO_FRAME_POINTER(PhysicalKernelAddress(deviceAddress)),
        PAGE_SIZE);
    auto* pciDevHdr = reinterpret_cast<PCIDeviceHeader*>(deviceAddress);
    if (pciDevHdr->VendorID == 0xffff) {
        Memory::unmap_region(
            handle,
            PhysicalKernelAddress(deviceAddress),
            PAGE_SIZE);
        return;
    }
    DBGMSG(
        "    Device {}:\n"
        "      Address: {}\n",
        deviceNumber,
        (void*)deviceAddress);

    if (pciDevHdr->HeaderType & (1u << 7)) {
        for (u64 function = 0; function < 8; ++function)
            enumerate_function(deviceAddress, function);
    }
    else
        enumerate_function(deviceAddress, 0);
}

void enumerate_bus(uintptr_t baseAddress, uintptr_t busNumber) {
    uintptr_t offset = busNumber << 20;
    uintptr_t busAddress = baseAddress + offset;
    // Memory::map((void*)bus_address, (void*)bus_address);
    DBGMSG(
        "[PCI]: Bus {}\n"
        "  Address: {}\n",
        busNumber,
        (void*)busAddress);
    for (u64 device = 0; device < 32; ++device)
        enumerate_device(busAddress, device);
}

void enumerate_pci(const ECAM::Base ecam) {
    std::print("[PCI]: Discovering devices... (ECAM:{:#x})\n", ecam.address);
    [[maybe_unused]] u64 systemDeviceLengthBefore = SYSTEM->Devices.size();

    constexpr auto max_bus = 256;
    for (uintptr_t bus_index = 0; bus_index < max_bus; ++bus_index)
        enumerate_bus(ecam.address, bus_index);

    DBGMSG("[PCI]: Found {} device(s)\n", SYSTEM->Devices.size() - systemDeviceLengthBefore);

    std::print("  \033[32mDone\033[0m\n\n");
}

void enumerate_pci(ACPI::MCFGHeader* mcfg) {
    std::print("[PCI]: Discovering devices... (MCFG:{})\n", (void*)mcfg);
    int entries = ((mcfg->Length) - sizeof(ACPI::MCFGHeader)) / sizeof(ACPI::DeviceConfig);
    DBGMSG("  Found {} MCFG entries\n", entries);
    [[maybe_unused]] u64 systemDeviceLengthBefore = SYSTEM->Devices.size();
    for (int t = 0; t < entries; ++t) {
        u64 devConAddr = (reinterpret_cast<u64>(mcfg)
                          + sizeof(ACPI::MCFGHeader)
                          + (sizeof(ACPI::DeviceConfig) * t));
        auto* devCon = reinterpret_cast<ACPI::DeviceConfig*>(devConAddr);

        DBGMSG(
            "    Entry {}\n"
            "      Base Address: {}\n"
            "      Start Bus:    {}\n"
            "      End Bus:      {}\n",
            t,
            (void*)devCon->BaseAddress,
            devCon->StartBus,
            devCon->EndBus);

        for (u64 bus = devCon->StartBus; bus < devCon->EndBus; ++bus) {
            enumerate_bus(
                PhysicalKernelAddress(PhysicalAddress(devCon->BaseAddress)).address,
                bus);
        }
    }

    DBGMSG("[PCI]: Found {} device(s)\n", SYSTEM->Devices.size() - systemDeviceLengthBefore);

    std::print("  \033[32mDone\033[0m\n\n");
}

}  // namespace PCI
