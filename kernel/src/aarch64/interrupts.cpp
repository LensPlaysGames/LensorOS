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

#include <aarch64/gic400.h>
#include <aarch64/interrupts.h>
#include <interrupts/interrupts.h>

extern "C" void end_of_interrupt(u8 irq) {
    // TODO
}
void enable_interrupt(u8 irq) {
    // TODO
}
void install_interrupt_handler(void* handler, u8 vector) {
    // TODO
}

extern "C" void handle_irq() {
    // TODO: CPU local storage
    if (gGIC) gGIC->handle_irq();
}

#include <e1000.h>
void e1000_interrupt_handler() {
    gE1000.handle_interrupt();
    end_of_interrupt(gE1000.irq_number());
}
