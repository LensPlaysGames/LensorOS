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

#ifndef LENSOR_OS_AARCH64_TIMER_H
#define LENSOR_OS_AARCH64_TIMER_H

#include <stdint.h>

struct ARMTimer {
    uint64_t frequency{20};
    uint64_t ticks_per_second{};
    uint64_t ticks_per_slice{};

    void initialize() {
        // Read the counter frequency (Hz) programmed by firmware/bootloader
        asm volatile("mrs %0, cntfrq_el0" : "=r"(ticks_per_second));

        // Disable the timer and mask its interrupt while configuring
        // Bit 0 (ENABLE) = 0, Bit 1 (IMASK) = 1
        asm volatile("msr cntv_ctl_el0, %0" ::"r"((uint64_t)2));

        // Load the countdown value (TVAL) in ticks
        // Writing TVAL automatically sets CVAL = CNTVCT_EL0 + TVAL
        if (frequency == 0) frequency = 1;
        ticks_per_slice = ticks_per_second / frequency;
        arm();

        // Enable the timer and unmask its interrupt
        // Bit 0 (ENABLE) = 1, Bit 1 (IMASK) = 0
        asm volatile("msr cntv_ctl_el0, %0" ::"r"((uint64_t)1));
        asm volatile("isb");
    }

    // Must be called every time the timer interrupt fires to re-arm the timer
    // for next interrupt.
    void arm() {
        asm volatile("msr cntv_tval_el0, %0" ::"r"(ticks_per_slice));
        asm volatile("isb");
    }
};

extern ARMTimer gTimer;

#endif /* LENSOR_OS_AARCH64_TIMER_H */
