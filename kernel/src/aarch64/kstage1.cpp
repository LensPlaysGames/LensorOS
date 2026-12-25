#include <aarch64/device_tree.h>
#include <aarch64/gic400.h>
#include <aarch64/timer.h>
#include <aarch64/uart.h>
#include <devices/devices.h>
#include <kstage1.h>
#include <memory/api.h>
#include <memory/common.h>
#include <memory/heap.h>
#include <memory/physical_memory_manager.h>
#include <panic.h>
#include <pci.h>
#include <system.h>
#include <uart.h>
#include <xhci_driver.h>

#include <memory>
#include <print>
#include <string_view>
#include <utility>

GIC400InterruptController* gGIC{nullptr};
ARMTimer gTimer{};
constexpr uintptr_t mmio_base{0xffffff2000000000};
uintptr_t mmio_offset{};
XHCIDriver* xhci_driver{};

extern "C" void virtual_timer_handler() {
    gTimer.arm();
    Time::do_tick();
    std::print("  {}ms\n", Time::milliseconds_since_boot());
}

extern "C" void xhci_handler() {
    if (xhci_driver) xhci_driver->handle_irq();
}

void kstage1(uintptr_t base, BootInfo* bInfo) {
    KERNEL_PHYSICAL = (uintptr_t)base;

    // FIXME: Get prekernel UART base address some other way...
    UART::Base
#ifdef LAFRITE
        = 0xc81004c0;
#else
        = 0x09000000;
#endif
    UART::initialize();
    UART::out_raw('^');
    UART::outc('\n');

    std::print("LensorOS Kernel loaded at {:#x}\n", base);

    // Setup physical memory allocator from EFI memory map.
    Memory::init_physical(
        bInfo->map,
        bInfo->mapSize,
        bInfo->mapDescSize);

    std::print("physical memory manager -- done\n");

    Memory::startup_handle = Memory::active_memory_space();

    // Setup dynamic memory allocation (`new`, `delete`).
    init_heap();

    std::print("heap initialized\n");

    SYSTEM = new System();

    // Informational/debug memory printout
    Memory::print_physmem();
    heap_print_debug_summed();

    fdt_header& fdt = *(fdt_header*)bInfo->devices;
    std::print("device tree: {}\n", bInfo->devices);
    dump_device_tree(&fdt);

    // NOTE: Everything after this untested on real metal LA FRITE
#ifdef LAFRITE
    hang();
#endif

    {  // ARM GICv2 MMIO interface
        auto interrupt_controller_base = probe_device_tree(&fdt, "arm,gic-400");
        auto gicc_base = probe_device_tree(&fdt, "arm,gic-400", 1);
        std::print(
            "arm,gic-400 interrupt controller: {}   gicc: {}\n",
            interrupt_controller_base.address,
            gicc_base.address);
        if (not interrupt_controller_base.address) {
            interrupt_controller_base = probe_device_tree(&fdt, "arm,cortex-a15-gic");
            gicc_base = probe_device_tree(&fdt, "arm,cortex-a15-gic", 1);
            std::print(
                "arm,cortex-a15-gic interrupt controller: {}    gicc: {}\n",
                interrupt_controller_base.address,
                gicc_base.address);
        }
        if ((not interrupt_controller_base.address) or (not gicc_base.address))
            hang();

        // TODO: request_mmio_space_address()
        auto intc_virtual_base = VirtualAddress(mmio_base + mmio_offset);
        mmio_offset += interrupt_controller_base.size;
        std::print(
            "[kstage1/GICD]: Mapping physical {:#x} to virtual {:#x}, {:#x} bytes\n",
            interrupt_controller_base.address,
            intc_virtual_base.address,
            interrupt_controller_base.size);
        Memory::map_region_mmio(
            Memory::startup_handle,
            intc_virtual_base,
            PhysicalAddress(interrupt_controller_base.address),
            interrupt_controller_base.size);

        auto gicc_virtual_base = VirtualAddress(mmio_base + mmio_offset);
        mmio_offset += gicc_base.size;
        std::print(
            "[kstage1/GICC]: Mapping physical {:#x} to virtual {:#x}, {:#x} bytes\n",
            gicc_base.address,
            gicc_virtual_base.address,
            gicc_base.size);
        Memory::map_region_mmio(
            Memory::startup_handle,
            gicc_virtual_base,
            PhysicalAddress(gicc_base.address),
            gicc_base.size);

        gGIC = new GIC400InterruptController{
            intc_virtual_base.address,
            gicc_virtual_base.address};
        std::print("[kstage1]: GIC {initialized}\n", __GREEN);

        gGIC->enable_irq(
            27,
            (uintptr_t)virtual_timer_handler,
            0x80,
            1,
            false);

        gTimer = ARMTimer{};
        gTimer.initialize();
        Time::set_frequency(gTimer.frequency);

        std::print(
            "[kstage1]: ARM Timer {initialized}\n"
            "  {}hz ({}hz base, {} ticks per slice)\n",
            __GREEN,
            gTimer.frequency,
            gTimer.ticks_per_second,
            gTimer.ticks_per_slice);

        // TODO: disarm timer until ready...
    }

    // PCI ECAM System Device Discovery
    auto ecam_base = probe_device_tree(&fdt, "pci-host-ecam-generic");
    if (ecam_base.address) {
        auto ecam_physical = PhysicalAddress(ecam_base.address);
        auto ecam_virtual = PhysicalKernelAddress(ecam_physical);
        PCI::enumerate_pci((PCI::ECAM::Base)(ecam_virtual.address));
    }

    // xHCI init
    {  // LA FRITE: probe device tree for dwc3, reset controller, clock controller, usb2 phy, etc.
        const auto xhci_base = probe_device_tree(&fdt, "snps,dwc3");
        std::print("[kstage1]: xhci via device tree: {}\n", (void*)xhci_base.address);
        if (xhci_base.address) {
            std::print("[XHCI]: physical base: {}\n", xhci_base.address);
            auto xhci_physical = PhysicalAddress(xhci_base.address);
            auto xhci_virtual = VirtualAddress(mmio_base + mmio_offset);
            mmio_offset += xhci_base.size;
            std::print(
                "[kstage1/xHCI]: Mapping physical {:#x} to virtual {:#x}, {:#x} bytes\n",
                xhci_physical.address,
                xhci_virtual.address,
                xhci_base.size);
            Memory::map_region_mmio(
                Memory::startup_handle,
                xhci_virtual,
                xhci_physical,
                xhci_base.size);

            xhci_driver = new XHCIDriver(xhci_virtual.address);
            xhci_driver->init();
        }
    }
    {  // QEMU: fetch system device populated from PCI enumeration
        auto xhci = SYSTEM->device(SYSDEV_MAJOR_COMMAND, SYSDEV_MINOR_XHCI);
        std::print("[kstage1]: xhci via SYSTEM: {}\n", (void*)xhci.get());
        if (xhci) {
            auto xhci_pci_header = ((Devices::XHCIDevice*)(xhci.get()))->Header;
            auto xhci_physical = PhysicalAddress(PCI::get_bar_address(xhci_pci_header));
            const auto xhci_size = PCI::get_bar_size(xhci_pci_header);
            std::print("[kstage1]: XHCI at {:#x}, {} bytes\n", xhci_physical.address, xhci_size);

            auto xhci_virtual = VirtualAddress(mmio_base + mmio_offset);
            mmio_offset += xhci_size;
            std::print(
                "[kstage1]: Mapping physical {:#x} to virtual {:#x}, {:#x} bytes\n",
                xhci_physical.address,
                xhci_virtual.address,
                xhci_size);
            Memory::map_region_mmio(
                Memory::startup_handle,
                xhci_virtual,
                xhci_physical,
                xhci_size);

            // Ensure PCI Memory Space (bit 1) & Bus Master (bit 2) are enabled,
            // and Interrupt Disable (bit 10) is cleared for legacy INTx.
            uint16_t cmd = xhci_pci_header->Header.Command;
            cmd |= (1u << 1) | (1u << 2);
            cmd &= ~(1u << 10);
            xhci_pci_header->Header.Command = cmd;

            uintptr_t ecam_offset = uintptr_t(xhci_pci_header) - ecam_base.address;
            uint8_t bus = (ecam_offset >> 20) & 0xffu;
            uint8_t device = (ecam_offset >> 15) & 0x1fu;
            uint8_t function = (ecam_offset >> 12) & 0x7u;
            uint32_t gic_intid = 0;
            auto pin = xhci_pci_header->InterruptPin;
            if (pin >= 1 and pin <= 4) {
                // parse interrupt-map from pci device tree

                // TODO: more robust way of fetching pci ecam node?
                auto pci_node = device_tree_node_by_compatible(&fdt, "pci-host-ecam-generic");
                if (pci_node.base) {
                    auto interrupt = pci_node.interrupt_from_map_by_pci(bus, device, function, pin);
                    if (interrupt.valid) {
                        std::print(
                            "[kstage1]: xHCI interrupt {valid}, ID {}, {}-triggered (from PCI Interrupt Map)\n",
                            __GREEN,
                            interrupt.id,
                            interrupt.edge_triggered ? "edge" : "level");
                        gic_intid = interrupt.id;
                    }
                    else {
                        std::print("[kstage1]: xHCI interrupt {invalid} (from PCI Interrupt Map)\n", __RED);
                    }
                }
            }

            xhci_driver = new XHCIDriver(xhci_virtual.address);

            if (gic_intid != 0)
                gGIC->enable_irq(
                    gic_intid,
                    (uintptr_t)xhci_handler,
                    0x80,
                    1,
                    false);

            xhci_driver->init();
        }
    }

    // enable IRQ
    asm volatile("msr daifclr, #2");

    // spin without halting irqs...
    while (true)
        asm volatile("wfi");

    hang();
}
