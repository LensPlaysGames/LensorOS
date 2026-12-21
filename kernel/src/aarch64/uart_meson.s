// Copyright 2022, Contributors To LensorOS.
// All rights reserved.
//
// This file is part of LensorOS.
//
// LensorOS is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// LensorOS is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with LensorOS. If not, see <https://www.gnu.org/licenses/>

.global asm_uart_char
.global asm_meson_uart_char
asm_uart_char:
asm_meson_uart_char:
    // Build frame
    sub     sp, sp, #32
    stp     x29, x30, [sp, #16]     // Store frame pointer + link register
    add     x29, sp, #16
    stp     x14, x15, [sp, #0]      // Save the scratch registers used below

    // MESON: 0xc81004c0
    movz x14, #0x04c0
    movk x14, #0xc810, lsl #16

    // Wait until UART FIFO is available
1:
    ldr w15, [x14, #0xc]
    tst w15, #0x00200000
    b.ne 1b

    // Write to Hardware UART FIFO
    str w0, [x14]
    dsb sy
    isb

    // Restore frame
    ldp     x14, x15, [sp, #0]
    ldp     x29, x30, [sp, #16]
    add     sp, sp, #32

    ret
