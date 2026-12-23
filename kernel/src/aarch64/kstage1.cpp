#include <aarch64/device_tree.h>
#include <aarch64/gic400.h>
#include <aarch64/timer.h>
#include <aarch64/uart.h>
#include <kstage1.h>
#include <memory/api.h>
#include <memory/common.h>
#include <memory/heap.h>
#include <memory/physical_memory_manager.h>
#include <panic.h>
#include <uart.h>

#include <print>
#include <string_view>

GIC400InterruptController* gGIC{nullptr};
ARMTimer gTimer{};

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

    // ARM GICv2 MMIO interface
    auto* interrupt_controller_base = probe_device_tree(&fdt, "arm,gic-400");
    auto* gicc_base = probe_device_tree(&fdt, "arm,gic-400", 1);
    std::print("arm,gic-400 interrupt controller: {}   gicc: {}\n", interrupt_controller_base, gicc_base);
    if (not interrupt_controller_base) {
        interrupt_controller_base = probe_device_tree(&fdt, "arm,cortex-a15-gic");
        gicc_base = probe_device_tree(&fdt, "arm,cortex-a15-gic", 1);
        std::print("arm,cortex-a15-gic interrupt controller: {}    gicc: {}\n", interrupt_controller_base, gicc_base);
    }
    if ((not interrupt_controller_base) or (not gicc_base))
        hang();

    // TODO: request_mmio_space_address()
    auto intc_virtual_base = VirtualAddress(0xffffff2000000000);
    std::print("Mapping physical {} to virtual {:#x}\n", interrupt_controller_base, intc_virtual_base.address);
    Memory::map_region_mmio(
        Memory::startup_handle,
        intc_virtual_base,
        PhysicalAddress(interrupt_controller_base),
        KiB(64));

    auto gicc_virtual_base = VirtualAddress(0xffffff2000000000 + KiB(64));
    std::print("Mapping physical {} to virtual {:#x}\n", gicc_base, gicc_virtual_base.address);
    Memory::map_region_mmio(
        Memory::startup_handle,
        gicc_virtual_base,
        PhysicalAddress(gicc_base),
        KiB(4));

    gGIC = new GIC400InterruptController{
        intc_virtual_base.address,
        gicc_virtual_base.address};

    gGIC->enable_irq(27, 0x80, 1, false);

    gTimer = ARMTimer{};
    gTimer.initialize();

    // enable IRQ
    asm volatile("msr daifclr, #2");

    // spin without halting irqs...
    while (true)
        asm volatile("wfi");

    hang();
}
