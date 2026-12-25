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

#ifndef LENSOROS_XHCI_H
#define LENSOROS_XHCI_H

#include <bitops.h>
#include <stdint.h>

/// Capability Register Length
/// 8 bits
#define XHCI_CAPREGOFF_CAPLENGTH 0
/// Interface Version Number
/// 16 bits
#define XHCI_CAPREGOFF_HCIVERSION 0x02
/// Structural Parameters 1
/// 32 bits
#define XHCI_CAPREGOFF_HCSPARAMS1 0x04
/// Structural Parameters 2
/// 32 bits
#define XHCI_CAPREGOFF_HCSPARAMS2 0x08
/// Structural Parameters 3
/// 32 bits
#define XHCI_CAPREGOFF_HCSPARAMS3 0x0c
/// Capability Parameters 1
/// 32 bits
#define XHCI_CAPREGOFF_HCCPARAMS1 0x10
/// Doorbell Offset
/// 32 bits
#define XHCI_CAPREGOFF_DBOFF 0x14
/// Runtime Register Space Offset
/// 32 bits
#define XHCI_CAPREGOFF_RTSOFF 0x18
/// Capability Parameters 2
/// 32 bits
#define XHCI_CAPREGOFF_HCCPARAMS2 0x1c

#define XHCI_HCSPARAMS1_NUM_DEVICE_SLOTS_BITOFF 0
#define XHCI_HCSPARAMS1_NUM_DEVICE_SLOTS_MASK GENMASK(7, XHCI_HCSPARAMS1_NUM_DEVICE_SLOTS_BITOFF)
#define XHCI_HCSPARAMS1_NUM_INTERRUPTERS_BITOFF 8
#define XHCI_HCSPARAMS1_NUM_INTERRUPTERS_MASK GENMASK(18, XHCI_HCSPARAMS1_NUM_INTERRUPTERS_BITOFF)
#define XHCI_HCSPARAMS1_NUM_PORTS_BITOFF 24
#define XHCI_HCSPARAMS1_NUM_PORTS_MASK GENMASK(31, XHCI_HCSPARAMS1_NUM_DEVICE_SLOTS_BITOFF)

/// 1 << this value == maximum value supported the Event Ring Segment Table
/// Base Size registers
#define XHCI_HCSPARAMS2_EVENT_RING_SEGMENT_TABLE_MAX_BITOFF 4
#define XHCI_HCSPARAMS2_EVENT_RING_SEGMENT_TABLE_MAX_MASK GENMASK(7, XHCI_HCSPARAMS2_EVENT_RING_SEGMENT_TABLE_MAX_BITOFF)

#define XHCI_HCSPARAMS2_SCRATCHPAD_BUFFERS_HI_BITOFF 21
#define XHCI_HCSPARAMS2_SCRATCHPAD_BUFFERS_HI_MASK GENMASK(25, XHCI_HCSPARAMS2_SCRATCHPAD_BUFFERS_HI_BITOFF)
#define XHCI_HCSPARAMS2_SCRATCHPAD_BUFFERS_LO_BITOFF 27
#define XHCI_HCSPARAMS2_SCRATCHPAD_BUFFERS_LO_MASK GENMASK(31, XHCI_HCSPARAMS2_SCRATCHPAD_BUFFERS_LO_BITOFF)

#define XHCI_HCCPARAMS1_EXTENDED_CAPS_BITOFF 16
#define XHCI_HCCPARAMS1_EXTENDED_CAPS_MASK GENMASK(31, XHCI_HCCPARAMS1_EXTENDED_CAPS_BITOFF)
#define XHCI_HCCPARAMS1_MAX_STREAMS_BITOFF 12
#define XHCI_HCCPARAMS1_MAX_STREAMS_MASK GENMASK(15, XHCI_HCCPARAMS1_MAX_STREAMS_BITOFF)
#define XHCI_HCCPARAMS1_CONTIGUOUS_FRAME_ID BIT(11)
#define XHCI_HCCPARAMS1_STOPPED_EDTLA BIT(10)
#define XHCI_HCCPARAMS1_STOPPED_SHORT_PACKET BIT(9)
#define XHCI_HCCPARAMS1_PARSE_ALL_EVENT_TRB BIT(8)
#define XHCI_HCCPARAMS1_NO_SECONDARY_STREAM_ID BIT(7)
#define XHCI_HCCPARAMS1_LATENCY_TOLERANT_MSG BIT(6)
#define XHCI_HCCPARAMS1_LIGHT_HC_RESET BIT(5)
#define XHCI_HCCPARAMS1_PORT_INDICATORS BIT(4)
#define XHCI_HCCPARAMS1_PORT_POWER_CONTROL BIT(3)
#define XHCI_HCCPARAMS1_CONTEXT_IS64 BIT(2)
#define XHCI_HCCPARAMS1_BANDWIDTH_NEGOTIATION BIT(1)
#define XHCI_HCCPARAMS1_IS64 BIT(0)

/// USB Command
#define XHCI_OPREGOFF_USBCMD 0
/// USB Status
#define XHCI_OPREGOFF_USBSTS 0x04
/// Page Size
#define XHCI_OPREGOFF_PAGESIZE 0x08
/// Device Notification Control
#define XHCI_OPREGOFF_DNCTRL 0x14
/// Command Ring Control
#define XHCI_OPREGOFF_CRCR 0x18
/// Device Context Base Address Array Pointer
#define XHCI_OPREGOFF_DCBAAP 0x30
/// Configure
#define XHCI_OPREGOFF_CONFIG 0x38

/// 0 -> stopped
/// 1 -> running
#define XHCI_USBCMD_RUN BIT(0)
#define XHCI_USBCMD_RESET BIT(1)
#define XHCI_USBCMD_INTERRUPTER_ENABLE BIT(2)
#define XHCI_USBCMD_HOST_SYSTEM_ERROR_ENABLE BIT(3)
#define XHCI_USBCMD_LIGHT_RESET BIT(7)
#define XHCI_USBCMD_SAVE_STATE BIT(8)
#define XHCI_USBCMD_RESTORE_STATE BIT(9)
#define XHCI_USBCMD_WRAP_EVENT_ENABLE BIT(10)
#define XHCI_USBCMD_U3_MFINDEX_ENABLE BIT(11)
#define XHCI_USBCMD_CONFIG_ENDPOINT_MAX_LATENCY_TOO_LARGE_ENABLE BIT(13)
#define XHCI_USBCMD_EXT_TBC_ENABLE BIT(14)
#define XHCI_USBCMD_EXT_TBC_TRB_STATUS_ENABLE BIT(15)
#define XHCI_USBCMD_VTIO_ENABLE BIT(16)

#define XHCI_USBSTS_HALTED BIT(0)      // HCH: Host Controller Halted (RO)
#define XHCI_USBSTS_HSE BIT(2)         // HSE: Host System Error (RW1C)
#define XHCI_USBSTS_EINT BIT(3)        // EINT: Event Interrupt (RW1C)
#define XHCI_USBSTS_PCD BIT(4)         // PCD: Port Change Detect (RW1C)
#define XHCI_USBSTS_NOT_READY BIT(11)  // CNR: Controller Not Ready (RO)
#define XHCI_USBSTS_HCE BIT(12)        // HCE: Host Controller Error (RO)

#define XHCI_PAGESIZE_BITOFF 0
/// Supports a page size of 2^(N+12) if bit N is set (1).
#define XHCI_PAGESIZE_MASK GENMASK(15, XHCI_PAGESIZE_BITOFF)

#define XHCI_CRCR_RCS BIT(0)  // Ring Cycle State (RW)
#define XHCI_CRCR_STOP BIT(1)
#define XHCI_CRCR_ABORT BIT(2)
#define XHCI_CRCR_ISRUNNING BIT(3)
/// Command Ring Pointer (RW) -- defaults to 0. This field defines high order
/// bits of the initial value of the 64-bit Command Ring Dequeue Pointer.
#define XHCI_CRCR_BASE GENMASK(63, 6)

/// PORTSC
#define XHCI_PORTREGOFF_STATUS_CONTROL 0
/// PORTPMSC Port Power Management Status and Control
#define XHCI_PORTREGOFF_POWER_MGMT 0x4
/// PORTLI
#define XHCI_PORTREGOFF_LINK_INFO 0x8
/// PORTHLPMC
#define XHCI_PORTREGOFF_HW_LPM_CONTROL 0xc

#define XHCI_RTREGOFF_INTR_BASE(n) (0x20u + (0x20u * (n)))
#define XHCI_RTREGOFF_IMAN(n) (XHCI_RTREGOFF_INTR_BASE(n) + 0x00u)
#define XHCI_RTREGOFF_IMOD(n) (XHCI_RTREGOFF_INTR_BASE(n) + 0x04u)
#define XHCI_RTREGOFF_ERSTSZ(n) (XHCI_RTREGOFF_INTR_BASE(n) + 0x08u)
#define XHCI_RTREGOFF_ERSTBA(n) (XHCI_RTREGOFF_INTR_BASE(n) + 0x10u)
#define XHCI_RTREGOFF_ERDP(n) (XHCI_RTREGOFF_INTR_BASE(n) + 0x18u)

// Base offset of Interrupter `n` from runtime base
#define XHCI_INTR_BASE(n) (0x20u + (0x20u * (n)))

// IMAN (Interrupter Management Register - 32-bit)
#define XHCI_IMAN(n) (XHCI_INTR_BASE(n) + 0x00u)  // 32-bit: Interrupter Management
#define XHCI_IMAN_IP BIT(0)                       // Interrupt Pending (RW1C) - Write 1 to clear!
#define XHCI_IMAN_IE BIT(1)                       // Interrupt Enable (RW)

// IMOD (Interrupter Moderation Register - 32-bit)
#define XHCI_IMOD(n) (XHCI_INTR_BASE(n) + 0x04u)  // 32-bit: Interrupter Moderation
#define XHCI_IMOD_INTERVAL GENMASK(15, 0)         // Interrupt Moderation Interval (in 250ns increments, default 4000 = 1ms)
#define XHCI_IMOD_COUNTER GENMASK(31, 16)         // Interrupt Moderation Counter (RW)

// ERSTSZ (Event Ring Segment Table Size - 32-bit)
#define XHCI_ERSTSZ(n) (XHCI_INTR_BASE(n) + 0x08u)  // 32-bit: Event Ring Segment Table Size
#define XHCI_ERSTSZ_MASK GENMASK(15, 0)             // Number of segments in ERST (bits [31:16] are RsvdZ)

// 0x0C is Reserved (4 bytes)

// ERSTBA (Event Ring Segment Table Base Address - 64-bit)
#define XHCI_ERSTBA(n) (XHCI_INTR_BASE(n) + 0x10u)  // 64-bit: Event Ring Segment Table Base Address
#define XHCI_ERSTBA_BASE GENMASK(63, 6)             // 64-byte aligned physical address of ERST

// ERDP (Event Ring Dequeue Pointer - 64-bit)
#define XHCI_ERDP(n) (XHCI_INTR_BASE(n) + 0x18u)  // 64-bit: Event Ring Dequeue Pointer
#define XHCI_ERDP_DESI GENMASK(2, 0)              // Dequeue ERST Segment Index (RW)
#define XHCI_ERDP_EHB BIT(3)                      // Event Handler Busy (RW1C) - Write 1 to clear!
#define XHCI_ERDP_PTR GENMASK(63, 4)              // 16-byte aligned physical address of current Event TRB

// Current Connect Status (RO)
#define XHCI_PORTSC_CCS (1u << 0)
// Port Enabled/Disabled (RW1CS)
#define XHCI_PORTSC_PED (1u << 1)
// Port Reset (RW1S)
#define XHCI_PORTSC_PR (1u << 4)
// Port Power (RWS)
#define XHCI_PORTSC_PP (1u << 9)
// Connect Status Change (RW1C)
#define XHCI_PORTSC_CSC (1u << 17)
// Port Reset Change (RW1C)
#define XHCI_PORTSC_PRC (1u << 21)
// Bits [23:17] are all RW1C
#define XHCI_PORTSC_RW1C_MASK 0x00fe0000u

#define XHCI_TRB_CYCLE BIT(0)
#define XHCI_TRB_TOGGLE_CYCLE BIT(1)

// TRANSFER RING TRB TYPES
#define XHCI_TRB_TYPE_NORMAL (1u << 10)
#define XHCI_TRB_TYPE_SETUP (2u << 10)
#define XHCI_TRB_TYPE_DATA (3u << 10)
#define XHCI_TRB_TYPE_STATUS (4u << 10)
#define XHCI_TRB_TYPE_ISOCHRONOUS (5u << 10)
#define XHCI_TRB_TYPE_LINK (6u << 10)
#define XHCI_TRB_TYPE_EVENT_DATA (7u << 10)
#define XHCI_TRB_TYPE_NO_OP (8u << 10)

// COMMAND RING TRB TYPES
#define XHCI_TRB_TYPE_ENABLE_SLOT (9u << 10)
#define XHCI_TRB_TYPE_DISABLE_SLOT (10u << 10)
#define XHCI_TRB_TYPE_ADDRESS_DEVICE (11u << 10)
#define XHCI_TRB_TYPE_CONFIG_EP (12u << 10)
#define XHCI_TRB_TYPE_EVALUATE_CONTEXT (13u << 10)
#define XHCI_TRB_TYPE_RESET_EP (14u << 10)
#define XHCI_TRB_TYPE_STOP_EP (15u << 10)
#define XHCI_TRB_TYPE_SET_TR_DEQUEUE (16u << 10)
#define XHCI_TRB_TYPE_RESET_DEVICE (17u << 10)
#define XHCI_TRB_TYPE_FORCE_EVENT (18u << 10)
#define XHCI_TRB_TYPE_NEGOTIATE_BW (19u << 10)
#define XHCI_TRB_TYPE_SET_LTV (20u << 10)
#define XHCI_TRB_TYPE_GET_PORT_BW (21u << 10)
#define XHCI_TRB_TYPE_FORCE_HEADER (22u << 10)
#define XHCI_TRB_TYPE_CMD_NO_OP (23u << 10)
#define XHCI_TRB_TYPE_GET_EXT_PROP (24u << 10)
#define XHCI_TRB_TYPE_SET_EXT_PROP (25u << 10)

// EVENT RING TRB TYPES
#define XHCI_TRB_TYPE_TRANSFER_EVENT (32u << 10)
#define XHCI_TRB_TYPE_CMD_COMPLETION (33u << 10)
#define XHCI_TRB_TYPE_PORT_STATUS (34u << 10)
#define XHCI_TRB_TYPE_BW_REQUEST (35u << 10)
#define XHCI_TRB_TYPE_DOORBELL_EVENT (36u << 10)
#define XHCI_TRB_TYPE_HC_EVENT (37u << 10)
#define XHCI_TRB_TYPE_DEV_NOTIFICATION (38u << 10)
#define XHCI_TRB_TYPE_MFINDEX_WRAP (39u << 10)

#define XHCI_TRB_ENDPOINT_ID(ep) (((uint32_t)(ep) & 0x1fu) << 16)
#define XHCI_TRB_GET_ENDPOINT_ID(ctrl) (((ctrl) >> 16) & 0x1fu)
#define XHCI_TRB_SLOT_ID(slot) (((uint32_t)(slot) & 0xffu) << 24)
#define XHCI_TRB_GET_SLOT_ID(ctrl) (((ctrl) >> 24) & 0xffu)

#define XHCI_TRB_OUT_XFER_LEN(len) ((uint32_t)(len) & 0x1ffffu)
#define XHCI_TRB_OUT_TD_SIZE(td) (((uint32_t)(td) & 0x1fu) << 17)
#define XHCI_TRB_OUT_INTR_TARGET(intr) (((uint32_t)(intr) & 0x3ffu) << 22)

#define XHCI_TRB_IN_GET_COMP_CODE(status) (((status) >> 24) & 0xffu)
#define XHCI_TRB_IN_GET_RESIDUAL(status) ((status) & 0xffffffu)

#define XHCI_COMP_INVALID 0u                      // Reserved / uninitialized
#define XHCI_COMP_SUCCESS 1u                      // Completed without error
#define XHCI_COMP_DATA_BUFFER_ERROR 2u            // Host memory DMA overrun/underrun
#define XHCI_COMP_BABBLE_DETECTED 3u              // Device sent more data than Max Packet Size
#define XHCI_COMP_USB_TRANSACTION_ERROR 4u        // Timeout, bad CRC, or bad PID on wire
#define XHCI_COMP_TRB_ERROR 5u                    // Malformed TRB, bad alignment, or invalid field
#define XHCI_COMP_STALL_ERROR 6u                  // Device returned STALL (endpoint is now Halted)
#define XHCI_COMP_RESOURCE_ERROR 7u               // Controller out of internal memory/resources
#define XHCI_COMP_BANDWIDTH_ERROR 8u              // Insufficient USB bus bandwidth for periodic EP
#define XHCI_COMP_NO_SLOTS_AVAILABLE 9u           // MaxSlotsEn limit reached on Enable Slot
#define XHCI_COMP_INVALID_STREAM_TYPE 10u         // Bad Stream ID / Stream Context
#define XHCI_COMP_SLOT_NOT_ENABLED 11u            // Command targeted an unallocated Slot ID
#define XHCI_COMP_EP_NOT_ENABLED 12u              // Doorbell rung on a Disabled endpoint
#define XHCI_COMP_SHORT_PACKET 13u                // Fewer bytes transferred than requested (normal for IN)
#define XHCI_COMP_RING_UNDERRUN 14u               // Isoch OUT ring empty when frame arrived
#define XHCI_COMP_RING_OVERRUN 15u                // Isoch IN ring empty when data arrived
#define XHCI_COMP_VF_EVENT_RING_FULL 16u          // Virtual Function Event Ring full
#define XHCI_COMP_PARAMETER_ERROR 17u             // Invalid field in Input Context (e.g., bad EP type)
#define XHCI_COMP_BANDWIDTH_OVERRUN 18u           // Isoch TD exceeded allocated bandwidth
#define XHCI_COMP_CONTEXT_STATE_ERROR 19u         // Command invalid for current Slot/EP state
#define XHCI_COMP_NO_PING_RESPONSE 20u            // USB3 device failed to respond to PING
#define XHCI_COMP_EVENT_RING_FULL 21u             // Driver isn't advancing ERDP fast enough
#define XHCI_COMP_INCOMPATIBLE_DEVICE 22u         // Device cannot operate on this port/hub
#define XHCI_COMP_MISSED_SERVICE 23u              // Host missed periodic Isoch/Interrupt service window
#define XHCI_COMP_COMMAND_RING_STOPPED 24u        // Command Ring stopped via USBCMD/CRCR abort
#define XHCI_COMP_COMMAND_ABORTED 25u             // Command canceled by Command Ring Abort
#define XHCI_COMP_STOPPED 26u                     // Transfer stopped by Stop Endpoint command
#define XHCI_COMP_STOPPED_LENGTH_INVALID 27u      // Transfer stopped; residual length is invalid
#define XHCI_COMP_STOPPED_SHORT_PACKET 28u        // Transfer stopped right after a short packet
#define XHCI_COMP_MAX_EXIT_LATENCY_TOO_LARGE 29u  // U1/U2 power state exit latency too high
#define XHCI_COMP_ISOCH_BUFFER_OVERRUN 31u        // Isoch IN packet larger than TD buffer
#define XHCI_COMP_EVENT_LOST 32u                  // Internal controller event queue overflow
#define XHCI_COMP_UNDEFINED 33u                   // Unspecified error
#define XHCI_COMP_INVALID_STREAM_ID 34u           // Invalid Stream ID on stream-enabled EP
#define XHCI_COMP_SECONDARY_BANDWIDTH_ERROR 35u   // Secondary bandwidth allocation failed
#define XHCI_COMP_SPLIT_TRANSACTION_ERROR 36u     // USB 2.0 hub TT split transaction failed

typedef struct xhci_trb {
    uint64_t parameter;
    uint32_t status;
    uint32_t control;  // Bits [15:10] = TRB Type, Bit [0] = Cycle bit (C)
} xhci_trb;

typedef struct xhci_event_ring_segment_table_entry {
    uint64_t ring_segment_base_address;  // 64-byte aligned physical address
    uint32_t ring_segment_size;          // Number of TRBs in this segment
    uint32_t reserved;
} xhci_event_ring_segment_table_entry;

#endif  // LENSOROS_XHCI_H
