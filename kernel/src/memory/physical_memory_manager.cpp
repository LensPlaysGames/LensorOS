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

#include <bitmap.h>
#include <cstr.h>
#include <debug.h>
#include <efi_memory.h>
#include <link_definitions.h>
#include <memory/api.h>
#include <memory/common.h>
#include <memory/paging.h>
#include <memory/physical_memory_manager.h>
#include <panic.h>

#ifdef x86_64
#include <x86_64/virtual_memory_manager.h>
#endif

#include <format>

// Uncomment the following directive for extra debug information output.
// #define DEBUG_PMM

#ifdef DEBUG_PMM
#define DBGMSG(...) std::print(__VA_ARGS__)
#else
#define DBGMSG(...)
#endif

uintptr_t KERNEL_PHYSICAL;

uintptr_t PhysicalOffset{0};

namespace Memory {
Bitmap FrameBitmap{0, nullptr};

u64 TotalFrameCount{0};
u64 FreeFrameCount{0};
u64 UsedFrameCount{0};
u64 MaxContiguousFreeFrames{0};

u64 FirstFreeFrame{0};

u64 total_ram() {
    return TotalFrameCount * PAGE_SIZE;
}
u64 free_ram() {
    return FreeFrameCount * PAGE_SIZE;
}
u64 used_ram() {
    return UsedFrameCount * PAGE_SIZE;
}

void print_physmem() {
    std::print("PHYSMEM:\n");
    for (usz i = 0; i + 1 < FrameBitmap.length();) {
        bool locked = FrameBitmap.get(i);
        bool last_locked = locked;
        usz begin = i;
        usz run = 1;
        // std::print("  begrun page at {:16x} is locked? {}\n", begin * PAGE_SIZE, last_locked);
        ++i;
        while (i < FrameBitmap.length()) {
            locked = FrameBitmap.get(i);
            if (locked != last_locked) break;
            ++run;
            ++i;
        }
        // std::print("  endrun page at {:16x} is locked? {}\n", i * PAGE_SIZE, locked);
        std::print(
            "  {}: {} pages beginning at {:16x} through {:16x}\n",
            last_locked ? "used" : "free",
            run,
            PhysicalOffset + begin * PAGE_SIZE,
            PhysicalOffset + (begin + run) * PAGE_SIZE);
    }
}

static constexpr usz address_to_index(void* address) {
    return ((PhysicalAddress(PhysicalKernelAddress(address)).address) - PhysicalOffset)
           / PAGE_SIZE;
}

void lock_page(void* address) {
    const usz index = address_to_index(address);
    // Page already locked.
    if (FrameBitmap.get(index))
        return;

    if (FrameBitmap.set(index, true)) {
        FreeFrameCount -= 1;
        UsedFrameCount += 1;
    }
}

void lock_pages(void* address, u64 numberOfPages) {
    for (u64 i = 0; i < numberOfPages; ++i)
        lock_page((void*)((u64)address + (i * PAGE_SIZE)));
}

void free_page_impl(void* address) {
    const usz index = address_to_index(address);
    if (FrameBitmap.set(index, false)) {
        if (index < FirstFreeFrame) {
            FirstFreeFrame = index;
        }
        UsedFrameCount -= 1;
        FreeFrameCount += 1;
    }
}

void free_page(void* address) {
    DBGMSG(
        "free_page():\n"
        "  Address:     {}\n"
        "  Free before: {}\n",
        address,
        FreeFrameCount);

    free_page_impl(address);

    DBGMSG(
        "  Free after:  {}\n"
        "\n",
        FreeFrameCount);
}

void free_pages(void* address, u64 numberOfPages) {
    DBGMSG(
        "free_pages():\n"
        "  Address:     {}\n"
        "  # of pages:  {}\n"
        "  Free before: {}\n",
        address,
        numberOfPages,
        FreeFrameCount);
    for (u64 i = 0; i < numberOfPages; ++i)
        free_page_impl((void*)((u64)address + (i * PAGE_SIZE)));

    DBGMSG(
        "  Free after:  {}\n"
        "\n",
        FreeFrameCount);
}

void* request_page() {
    DBGMSG(
        "request_page():\n"
        "  Free pages:            {}\n"
        "  Max run of free pages: {}\n"
        "\n",
        FreeFrameCount,
        MaxContiguousFreeFrames);
    for (; FirstFreeFrame < TotalFrameCount; ++FirstFreeFrame) {
        if (FrameBitmap.get(FirstFreeFrame) == false) {
            void* addr = (void*)(FROM_FRAME_POINTER(PhysicalAddress(PhysicalOffset + FirstFreeFrame * PAGE_SIZE))).address;
            lock_page(addr);
            FirstFreeFrame += 1;  // Eat current page.
            DBGMSG(
                "  Successfully fulfilled memory request: {}\n"
                "\n",
                addr);
            return addr;
        }
    }
    // TODO: Page swap from/to file on disk.
    panic("\033[31mRan out of memory in request_page() :^<\033[0m\n");
    return nullptr;
}

void* request_pages(u64 numberOfPages) {
    // Can't allocate nothing!
    if (numberOfPages == 0)
        return nullptr;
    // One page is easier to allocate than a run of contiguous pages.
    if (numberOfPages == 1)
        return request_page();
    // Can't allocate something larger than the amount of free memory.
    if (numberOfPages > FreeFrameCount) {
        std::print(
            "request_pages(): \033[31mERROR\033[0m:: "
            "Number of pages requested, {}, is larger than amount of pages available.",
            numberOfPages);
        return nullptr;
    }
    if (numberOfPages > MaxContiguousFreeFrames) {
        std::print(
            "request_pages(): \033[31mERROR\033[0m:: "
            "Number of pages requested, {}, is larger than any contiguous run of pages available.",
            numberOfPages);
        return nullptr;
    }

    DBGMSG(
        "request_pages():\n"
        "  # of pages requested:  {}\n"
        "  Free pages:            {}\n"
        "  Max run of free pages: {}\n"
        "\n",
        numberOfPages,
        FreeFrameCount,
        MaxContiguousFreeFrames);

    for (u64 i = FirstFreeFrame; i < FrameBitmap.length(); ++i) {
        // Skip locked pages.
        if (FrameBitmap[i] == true)
            continue;

        // If page is free, check if entire `numberOfPages` run is free.
        u64 index = i;
        u64 run = 0;

        while (FrameBitmap[index] == false) {
            run++;
            index++;

            if (index >= FrameBitmap.length()) {
                // TODO: No memory matching criteria, should
                //   probably do a page swap from disk or something.
                panic("\033[0mRan out of memory in request_pages() :^<\033[0m\n");
                return nullptr;
            }
            if (run >= numberOfPages) {
                auto physical_address = PhysicalAddress(PhysicalOffset + i * PAGE_SIZE);
                void* out = (void*)(FROM_FRAME_POINTER(physical_address).address);
                lock_pages(out, numberOfPages);
                DBGMSG(
                    "  Successfully fulfilled memory request: {}\n"
                    "\n",
                    out);
                return out;
            }
        }
        // If this point is reached, it means run was not long enough.
        // Start searching for next run after the run we've already determined is not long enough.
        i = index;
    }
    return nullptr;
}

constexpr u64 InitialPageBitmapMaxAddress = MiB(64);
constexpr u64 InitialPageBitmapPageCount = InitialPageBitmapMaxAddress / PAGE_SIZE;
constexpr u64 InitialPageBitmapSize = InitialPageBitmapPageCount / 8;
// TODO: Place in .init section or something so we can reclaim this after
// kernel is booted.
u8 InitialPageBitmap[InitialPageBitmapSize];

void init_physical(EFI_MEMORY_DESCRIPTOR* memMap, u64 size, u64 entrySize) {
    DBGMSG(
        "Attempting to initialize physical memory\n"
        "Searching for largest free contiguous memory region under {:#016x}\n",
        InitialPageBitmapMaxAddress);

    // Calculate number of entries within memoryMap array.
    u64 entries = size / entrySize;

    // Determine space addressable by initial page bitmap (determine first
    // address of usable physical memory, offset initial page bitmap to that
    // address).
    for (u64 i = 0; i < entries; ++i) {
        EFI_MEMORY_DESCRIPTOR* desc = (EFI_MEMORY_DESCRIPTOR*)((u64)memMap + (i * entrySize));
        if (desc->type == 7) {
            PhysicalOffset = (uintptr_t)desc->physicalAddress;
            // 2MiB align (21 bit)
            PhysicalOffset >>= 21;
            PhysicalOffset <<= 21;
            break;
        }
    }

    // Find largest free and usable contiguous region of memory
    // within space addressable by initial page bitmap.
    void* largestFreeMemorySegment{nullptr};
    u64 largestFreeMemorySegmentPageCount{0};
    for (u64 i = 0; i < entries; ++i) {
        EFI_MEMORY_DESCRIPTOR* desc = (EFI_MEMORY_DESCRIPTOR*)((u64)memMap + (i * entrySize));
        if (desc->type == 7
            and uintptr_t(desc->physicalAddress) >= MiB(1)
            and desc->numPages > largestFreeMemorySegmentPageCount
            and uintptr_t(desc->physicalAddress) < PhysicalOffset + InitialPageBitmapMaxAddress) {
            largestFreeMemorySegment = desc->physicalAddress;
            auto max_remaining_bytes = (PhysicalOffset + InitialPageBitmapMaxAddress) - uintptr_t(desc->physicalAddress);
            auto max_remaining_pages = max_remaining_bytes / PAGE_SIZE;
            largestFreeMemorySegmentPageCount = std::min(desc->numPages, max_remaining_pages);
        }
        TotalFrameCount += desc->numPages;
    }
    std::print(
        "[PHYS]: {}MiB\n"
        "        {}MiB contiguous\n",
        TO_MiB(TotalFrameCount * PAGE_SIZE),
        TO_MiB(largestFreeMemorySegmentPageCount * PAGE_SIZE));
    if (largestFreeMemorySegment == nullptr
        || largestFreeMemorySegmentPageCount == 0) {
        std::print(
            "\033[31mERROR:\033[0m "
            "Could not find free memory segment during "
            "physical memory manager intialization.");
        hang();
    }

    // Use pre-allocated memory region for initial physical page bitmap.
    FrameBitmap.move(
        InitialPageBitmapSize,
        (u8*)&InitialPageBitmap[0]);
    FreeFrameCount = TotalFrameCount;
    UsedFrameCount = 0;

    // Lock all pages in initial bitmap.
    lock_pages(
        (void*)PhysicalKernelAddress(PhysicalAddress(uintptr_t(0))).address,
        InitialPageBitmapPageCount);

    // Unlock free pages in bitmap.
    for (u64 i = 0; i < entries; ++i) {
        auto* desc = (EFI_MEMORY_DESCRIPTOR*)((u64)memMap + (i * entrySize));
        if (desc->type == 7
            and uintptr_t(desc->physicalAddress) >= MiB(1)
            and uintptr_t(desc->physicalAddress) >= PhysicalOffset
            and uintptr_t(desc->physicalAddress) < PhysicalOffset + InitialPageBitmapMaxAddress) {
            DBGMSG(
                "Freeing {} pages starting at {:#016x} according to EFI\n",
                desc->numPages,
                (uintptr_t)desc->physicalAddress);
            free_pages(
                (void*)PhysicalKernelAddress(PhysicalAddress((uintptr_t)desc->physicalAddress - PhysicalOffset)).address,
                desc->numPages);
            if (desc->numPages > MaxContiguousFreeFrames)
                MaxContiguousFreeFrames = desc->numPages;
        }
    }

    /** NO ALLOCATION ALLOWED UNTIL KERNEL AND BITMAP ARE LOCKED */

    // Lock the kernel (in case it was just freed).
    // NOTE: initial bitmap is within kernel, so this accomplishes both.
    const usz kernelByteCount = (u64)&KERNEL_END - (u64)&KERNEL_START;
    const usz kernelPageCount = kernelByteCount / PAGE_SIZE;
    lock_pages(
        (void*)FROM_FRAME_POINTER(PhysicalAddress(KERNEL_PHYSICAL)).address,
        kernelPageCount);

    // Map up to the entire amount of physical memory present or the max
    // amount addressable given the size limitation of the pre-allocated
    // bitmap.
    // TODO: `.text` + `.rodata` should be read only.
    // We should probably wait until we can parse the kernel executable file,
    // then just re-map those as not writable.
    auto activePML4 = Memory::active_memory_space();
    auto phys = PhysicalAddress(PhysicalOffset);
    auto virt = FROM_FRAME_POINTER(phys);
    map_region_kernel(
        activePML4,
        virt,
        phys,
        TotalFrameCount * PAGE_SIZE);

    // TLB flush (virtual -> physical mappings cache reset)
    invalidate_tlb();

    // Debug Check-in
    print_physmem();
    Memory::print_memory_space(activePML4);

    // Calculate total number of bytes needed for a physical page
    // bitmap that covers hardware's actual amount of memory present.
    u64 bitmapSize = (TotalFrameCount + 8 - 1) / 8;
    usz bitmapPages = (bitmapSize + PAGE_SIZE - 1) / PAGE_SIZE;

    // Use the initial pre-allocated page bitmap as a guide
    // for where to allocate new bitmap.
    auto* new_bitmap = Memory::request_pages(bitmapPages);
    FrameBitmap.move(
        bitmapSize,
        (u8*)new_bitmap);

    // Lock all pages past the domain of the original allocation bitmap.
    // This ensures we don't accidentally attempt to utilize memory that is
    // not actually for us to use.
    lock_pages(
        (void*)PhysicalKernelAddress(PhysicalAddress(uintptr_t(InitialPageBitmapMaxAddress))).address,
        TotalFrameCount + 1 - InitialPageBitmapPageCount);

    // Anything we ignored previously due to the size constraints of the
    // initial bitmap may now be utilized.
    for (u64 i = 0; i < entries; ++i) {
        auto* desc = (EFI_MEMORY_DESCRIPTOR*)((u64)memMap + (i * entrySize));
        if (desc->type == (u32)EFI::MemoryDescriptorType::ConventionalMemory
            and uintptr_t(desc->physicalAddress) >= PhysicalOffset + InitialPageBitmapMaxAddress) {
            free_pages(
                (void*)PhysicalKernelAddress(PhysicalAddress((uintptr_t)desc->physicalAddress - PhysicalOffset)).address,
                desc->numPages);
            if (desc->numPages > largestFreeMemorySegmentPageCount) {
                largestFreeMemorySegment = desc->physicalAddress;
                largestFreeMemorySegmentPageCount = desc->numPages;
            };
            if (desc->numPages > MaxContiguousFreeFrames)
                MaxContiguousFreeFrames = desc->numPages;
        }
    }

    /* The frame bitmap itself takes up space within the largest free memory segment.
     * As every memory segment was just set back to free in the bitmap, it's
     *   important to re-lock the frame bitmap so it doesn't get trampled on
     *   when allocating more memory.
     */
    lock_pages(
        FrameBitmap.base(),
        (FrameBitmap.length() / PAGE_SIZE) + 1);

    // Lock the kernel in the new frame bitmap (in case it already isn't).
    lock_pages(
        (void*)FROM_FRAME_POINTER(PhysicalAddress(KERNEL_PHYSICAL)).address,
        kernelPageCount);

    std::print(
        "[PHYS]: {}MiB\n"
        "        {}MiB contiguous\n",
        TO_MiB(TotalFrameCount * PAGE_SIZE),
        TO_MiB(largestFreeMemorySegmentPageCount * PAGE_SIZE));

    // Calculate space that is lost due to page alignment.
    u64 deadSpace{0};
    // NOTE: very closely linked to kernel.ld linker script.
    deadSpace += (u64)&DATA_START - (u64)&TEXT_END;
    deadSpace += (u64)&READ_ONLY_DATA_START - (u64)&DATA_END;
    deadSpace += (u64)&BLOCK_STARTING_SYMBOLS_START - (u64)&READ_ONLY_DATA_END;
    u64 kernelSize = reinterpret_cast<u64>(&KERNEL_END)
                     - reinterpret_cast<u64>(&KERNEL_START);
    u64 textSize = reinterpret_cast<u64>(&TEXT_END)
                   - reinterpret_cast<u64>(&TEXT_START);
    u64 dataSize = reinterpret_cast<u64>(&DATA_END)
                   - reinterpret_cast<u64>(&DATA_START);
    u64 rodataSize = reinterpret_cast<u64>(&READ_ONLY_DATA_END)
                     - reinterpret_cast<u64>(&READ_ONLY_DATA_START);
    u64 bssSize = reinterpret_cast<u64>(&BLOCK_STARTING_SYMBOLS_END)
                  - reinterpret_cast<u64>(&BLOCK_STARTING_SYMBOLS_START);

    std::print(
        "\033[32m"
        "Physical memory initialized"
        "\033[0m\n"
        "  Physical memory mapped from {:#016x} thru {:#016x} ({}MiB)\n"
        "  Kernel loaded at {:#016x} ({}MiB)\n"
        "  Kernel mapped from {:#016x} thru {:#016x} ({}KiB)\n"
        "    .text:   {:#016x} thru {:#016x} ({} bytes)\n"
        "    .data:   {:#016x} thru {:#016x} ({} bytes)\n"
        "    .rodata: {:#016x} thru {:#016x} ({} bytes)\n"
        "    .bss:    {:#016x} thru {:#016x} ({} bytes)\n"
        "    Lost to page alignment: {} bytes\n"
        "\n",
        PHYSICAL_BASE,
        PHYSICAL_BASE + total_ram(),
        TO_MiB(total_ram()),
        u64(KERNEL_PHYSICAL),
        TO_MiB(KERNEL_PHYSICAL),
        u64(&KERNEL_START),
        u64(&KERNEL_END),
        TO_KiB(kernelSize),
        u64(&TEXT_START),
        u64(&TEXT_END),
        textSize,
        u64(&DATA_START),
        u64(&DATA_END),
        dataSize,
        u64(&READ_ONLY_DATA_START),
        u64(&READ_ONLY_DATA_END),
        rodataSize,
        u64(&BLOCK_STARTING_SYMBOLS_START),
        u64(&BLOCK_STARTING_SYMBOLS_END),
        bssSize,
        deadSpace);
}

void print_debug_kib() {
    std::print(
        "Memory Manager Debug Information:\n"
        "  Total Memory: {}KiB\n"
        "  Free Memory: {}KiB\n"
        "  Used Memory: {}KiB\n"
        "\n",
        TO_KiB(total_ram()),
        TO_KiB(free_ram()),
        TO_KiB(used_ram()));
}

void print_debug_mib() {
    std::print(
        "Memory Manager Debug Information:\n"
        "  Total Memory: {}MiB\n"
        "  Free Memory: {}MiB\n"
        "  Used Memory: {}MiB\n"
        "\n",
        TO_MiB(total_ram()),
        TO_MiB(free_ram()),
        TO_MiB(used_ram()));
}

void print_debug() {
    if (total_ram() > MiB(64))
        print_debug_mib();
    else
        print_debug_kib();
}

PhysicalKernelAddress request_memory(size_t byte_amount) {
    return PhysicalKernelAddress(
        request_pages(
            (byte_amount + PAGE_SIZE - 1) / PAGE_SIZE));
}

void release_memory(PhysicalKernelAddress address, size_t byte_amount) {
    free_pages(
        (void*)address.address,
        (byte_amount + PAGE_SIZE - 1) / PAGE_SIZE);
}

}  // namespace Memory
