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
 * along with LensorOS. If not, see <https://www.gnu.org/licenses>
 */

#ifndef LENSOR_OS_AARCH64_GIC400_H
#define LENSOR_OS_AARCH64_GIC400_H

#include <aarch64/timer.h>
#include <memory/api.h>
#include <stdint.h>
#include <time.h>

#include <print>

struct GIC400InterruptController {
    uintptr_t GICDBase{};
    uintptr_t GICCBase{};

    static constexpr size_t MaxIRQ = 1024;
    uintptr_t* IRQHandlerTable{};

    GIC400InterruptController(uintptr_t gicd_base, uintptr_t gicc_base)
        : GICDBase(gicd_base), GICCBase(gicc_base) {
        IRQHandlerTable = (uintptr_t*)Memory::request_memory(MaxIRQ * sizeof(uintptr_t)).address;

        // Disable GICD during configuration
        *gicd_ctl() = 0;

        uint32_t max_irqs = 32 * ((*gicd_type() & 0x1F) + 1);

        // Mask and clear all interrupts
        for (uint32_t i = 0; i < max_irqs / 32; ++i) {
            *gicd_icenable(i) = 0xffffffff;
            *gicd_icpend(i) = 0xffffffff;
            *gicd_igroup(i) = 0xffffffff;
        }

        // Set default priority (0xa0) and route all SPIs (IRQ >= 32) to CPU 0
        for (uint32_t i = 32; i < max_irqs; i += 4) {
            *gicd_ipriority(i / 4) = 0xa0a0a0a0;
            *gicd_itargets(i / 4) = 0x01010101;
        }

        // Enable Distributor (Bit 0 = Group 0, Bit 1 = Group 1)
        *gicd_ctl() = 0b11;

        per_cpu_init();
    }

    void per_cpu_init() {
        *gicd_igroup(0) = 0;
        // Allow all interrupt priorities (0x00 = highest, 0xff = lowest/masked)
        *gicc_pm() = 0xff;
        // No priority grouping split
        *gicc_bp() = 0x0;
        // Enable Group 0 (and Group 1 if running in Non-Secure EL1 under U-Boot/ATF)
        *gicc_ctl() = 0x3;
    }

    // Each bit of cpu_mask corresponds to a CPU. Bit 0 is CPU 0, etc.
    void enable_irq(uint32_t irq, uintptr_t handler, uint8_t priority, uint8_t cpu_mask, bool edge_triggered) {
        std::print("Installing handler {} for IRQ {} in table at {}\n", (void*)handler, irq, (void*)IRQHandlerTable);
        IRQHandlerTable[irq] = handler;

        // Set priority (byte-accessible on GIC-400, or read-modify-write 32-bit word)
        uint32_t prio_shift = (irq % 4) * 8;
        uint32_t prio_val = *gicd_ipriority(irq / 4);
        prio_val = (prio_val & ~(uint32_t(0xff) << prio_shift))
                   | ((uint32_t)priority << prio_shift);
        *gicd_ipriority(irq / 4) = prio_val;

        if (irq >= 32) {
            // Route SPIs (IDs >= 32) to target CPU(s)
            uint32_t targ_shift = (irq % 4) * 8;
            uint32_t targ_val = *gicd_itargets(irq / 4);
            targ_val = (targ_val & ~(0xFFU << targ_shift)) | ((uint32_t)cpu_mask << targ_shift);
            *gicd_itargets(irq / 4) = targ_val;

            // Configure trigger mode
            uint32_t cfg_shift = ((irq % 16) * 2) + 1;
            uint32_t cfg_val = *gicd_icfg(irq / 16);
            if (edge_triggered)
                cfg_val |= (uint32_t(1) << cfg_shift);
            else
                cfg_val &= ~(uint32_t(1) << cfg_shift);

            *gicd_icfg(irq / 16) = cfg_val;
        }

        *gicd_igroup(irq / 32) &= ~(uint32_t(1) << (irq % 32));

        // Unmask interrupt
        *gicd_isenable(irq / 32) = (uint32_t(1) << (irq % 32));
    }

    void handle_irq() {
        const uint32_t iar = *gicc_ia();
        const uint32_t irq_id = iar & 0x3ff;

        // 1022 and 1023 are spurious interrupts; do not write EOIR for them
        if (irq_id >= 1020)
            return;

        std::print("[GIC400]: IRQ {}\n", irq_id);

        auto handler = IRQHandlerTable[irq_id];
        std::print("  handler {}\n", (void*)handler);
        if (handler) ((void (*)(void))handler)();

        // Signal End of Interrupt using the exact raw IAR value (preserves CPUID for SGIs)
        *gicc_eoi() = iar;
    }

private:
    volatile uint32_t* gicd_ctl() {
        return (volatile uint32_t*)(GICDBase + 0x00);
    }
    volatile uint32_t* gicd_type() {
        return (volatile uint32_t*)(GICDBase + 0x04);
    }
    volatile uint32_t* gicd_igroup(uint32_t n) {
        return (volatile uint32_t*)(GICDBase + 0x80 + (n * 4));
    }
    volatile uint32_t* gicd_isenable(uint32_t n) {
        return (volatile uint32_t*)(GICDBase + 0x100 + (n * 4));
    }
    volatile uint32_t* gicd_icenable(uint32_t n) {
        return (volatile uint32_t*)(GICDBase + 0x180 + (n * 4));
    }
    volatile uint32_t* gicd_icpend(uint32_t n) {
        return (volatile uint32_t*)(GICDBase + 0x280 + (n * 4));
    }
    volatile uint32_t* gicd_ipriority(uint32_t n) {
        return (volatile uint32_t*)(GICDBase + 0x400 + (n * 4));
    }
    volatile uint32_t* gicd_itargets(uint32_t n) {
        return (volatile uint32_t*)(GICDBase + 0x800 + (n * 4));
    }
    volatile uint32_t* gicd_icfg(uint32_t n) {
        return (volatile uint32_t*)(GICDBase + 0xc00 + (n * 4));
    }

    volatile uint32_t* gicc_ctl() {
        return (volatile uint32_t*)(GICCBase + 0x00);
    }
    volatile uint32_t* gicc_pm() {
        return (volatile uint32_t*)(GICCBase + 0x04);
    }
    volatile uint32_t* gicc_bp() {
        return (volatile uint32_t*)(GICCBase + 0x08);
    }
    volatile uint32_t* gicc_ia() {
        return (volatile uint32_t*)(GICCBase + 0x0c);
    }
    volatile uint32_t* gicc_eoi() {
        return (volatile uint32_t*)(GICCBase + 0x10);
    }
};

extern GIC400InterruptController* gGIC;

#endif  // LENSOR_OS_AARCH64_GIC400_H
