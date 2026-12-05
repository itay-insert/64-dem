#include <stddef.h>
#include <stdbool.h>
#include "x86-64/paging.h"
#include "x86-64/memory/memory_helpers.h"
#include "x86-64/memory/frame_allocator.h"
#include "x86-64/memory/virtual_allocator.h"
#include "x86-64/memory/dma.h"
#include "x86-64/memory/dma_internal.h"
#include "x86-64/memory/pagepool.h"
#include "drivers/display/vga.h"



dma_ret allocate_dma(u64 size) {
    dma_ret ret = {0};
    u64 pages = (size + sizeof(dma_descriptor) + 4095) >> 12;
    ret.SizeInPages = pages;
    if (dma_header == NULL) {
        spin_lock(&dma_lock);
        EFI_MEMORY_DESCRIPTOR allocation = vmalloc(DMA_POOL, 1, 0x03);
        if (allocation.Attribute != 0) {
            ret.status = 1;
            spin_unlock(&dma_lock);
            return ret;
        }
        dma_top += 0x1000;
        dma_header = (dma_entry *)DMA_POOL;
        dma_header->status = Header;
        dma_header->SizeInPages = (4096 / sizeof(dma_entry)) - 1;
        dma_limit = (int)dma_header->SizeInPages;
        dma_header->next_entry = NULL;
        spin_unlock(&dma_lock);
    }

    if (dma_entries == 0) {
        spin_lock(&dma_lock);
        dma_start = (dma_entry *)((u8 *)dma_header + sizeof(dma_entry));
        dma_start->next_entry = NULL;
        dma_start->SizeInPages = pages;
        dma_start->status = Used;
        dma_latest = dma_start;
        dma_entries++;
        dma_header->SizeInPages--;
        spin_unlock(&dma_lock);
        EFI_MEMORY_DESCRIPTOR frame = {0};
        frame.PhysicalStart = alloc_pages(pages);
    
        frame.VirtualStart = DMA_BASE;
        create_mapping(DMA_BASE, frame.PhysicalStart, pages, 0x03, KernelPML4);
        flush_pages(DMA_BASE, pages);
        dma_descriptor *header = 
            (dma_descriptor *)(frame.VirtualStart+((pages<<12)-sizeof(dma_descriptor)));
        memcpy(header->sign, "DMA_POOL", 8);
        header->status = 1; // metadata for freeing the region
        header->SizeInPages = pages;
        header->home_entry = dma_start;

        ret.status = 0;
        ret.physical_address = frame.PhysicalStart;
        ret.virtual_address = frame.VirtualStart;

        return ret;
    }

    u64 free_pages = 0;
    u64 free_base = DMA_BASE;
    u64 cursor = DMA_BASE;
    dma_entry *entry = dma_start;
    dma_entry *free_entry = NULL;
    spin_lock(&dma_lock);
    while (entry != NULL) {
        if (entry->status == Free) {
            if (free_entry == NULL) {
                free_entry = entry;
                free_base = cursor;
            }
            free_pages += entry->SizeInPages;
            if (free_pages >= pages) break;
        } else {
            free_entry = NULL;
            free_pages = 0;
            free_base = cursor + (entry->SizeInPages << 12);
        }
        cursor += entry->SizeInPages << 12;
        entry = entry->next_entry;
    }


    int entries_used = 0;
    if (free_pages < pages) {
        entry = dma_header;
        int entries_limit = (int)entry->SizeInPages;
        while (entries_limit == NoEntriesLeft) {
            if (entry->next_entry == NULL) {
                EFI_MEMORY_DESCRIPTOR allocation = vmalloc(dma_top, 1, 0x03);
                if (allocation.Attribute != 0) {
                    ret.status = 1;
                    spin_unlock(&dma_lock);
                    return ret;
                }
                dma_entry *new_page = (dma_entry *)allocation.VirtualStart;
                dma_top += 0x1000;
                dma_metadata_pages++;
                new_page->status = Header;
                new_page->next_entry = NULL;
                new_page->SizeInPages = dma_limit;
                entry->next_entry = new_page;
                dma_latest->next_entry = (dma_entry *)((u8 *)new_page + sizeof(dma_entry));
                dma_latest = dma_latest->next_entry;
            }

            entry = entry->next_entry;
            entries_limit = (int)entry->SizeInPages;
        }
        if (entries_limit != dma_limit || dma_metadata_pages == 0) {
            dma_latest->next_entry = (dma_entry *)((u8 *)dma_latest + sizeof(dma_entry));
            dma_latest = dma_latest->next_entry;
        }
        dma_entries++;
        entry->SizeInPages--;
        dma_latest->status = Used;
        dma_latest->SizeInPages = pages - free_pages;
        dma_latest->next_entry = NULL;
        entries_used++;
        if (free_pages > 0) {
            entry = free_entry;
            while (entry != dma_latest) {
                entry->status = Used;
                entries_used++;
                entry = entry->next_entry;
            }
        } else free_entry = dma_latest;
    } else {
        entry = free_entry;
        u64 claimed_pages = 0;
        while (claimed_pages < pages) {
            entry->status = Used;
            claimed_pages += entry->SizeInPages;
            entries_used++;
            entry = entry->next_entry;
        }
    }
    

    spin_unlock(&dma_lock);
    EFI_MEMORY_DESCRIPTOR allocation = {0};
    allocation.PhysicalStart = alloc_pages(pages);
    allocation.VirtualStart = free_base;
    create_mapping(free_base, allocation.PhysicalStart, pages, 0x03, KernelPML4);
    flush_pages(free_base, pages);
    dma_descriptor *header = 
        (dma_descriptor *)(allocation.VirtualStart+((pages<<12)-sizeof(dma_descriptor)));
    
    memcpy(header->sign, "DMA_POOL", 8);
    header->status = entries_used; // metadata for freeing the region
    header->SizeInPages = pages;
    header->home_entry = free_entry;

    ret.status = 0;
    ret.physical_address = allocation.PhysicalStart;
    ret.virtual_address = allocation.VirtualStart;

    return ret;
}




void free_dma(u64 Base) {
    spin_lock(&dma_lock);

    dma_descriptor *ptr = (dma_descriptor *)find_descriptorBase(Base);
    dma_entry *pool_entry = ptr->home_entry;
    int entries_used = ptr->status;
    EFI_MEMORY_DESCRIPTOR allocation = {0};
    allocation.VirtualStart = Base;
    allocation.NumberOfPages = ptr->SizeInPages;
    u64 pages = ptr->SizeInPages;
    PAGING_LOOKUP_DESCRIPTOR lookup = paging_lookup(allocation.VirtualStart, KernelPML4);
    allocation.PhysicalStart = lookup.physical_address;
    free_pages(allocation.PhysicalStart, allocation.NumberOfPages);

    for (int i = 0; i < entries_used; i++) {
        if (pool_entry->status != Header) {
            pool_entry->status = Free;
            dma_entry *page_header = find_header(pool_entry);
            page_header->SizeInPages++;
        }
        pool_entry = pool_entry->next_entry;
    }


    for (int j = dma_metadata_pages; j > 0; j--) {
        pool_entry = dma_header;

        for (int i = 0; i < j; i++) {
            pool_entry = pool_entry->next_entry;
        }

        if (pool_entry->SizeInPages == (u64)dma_limit) {
            dma_entry *first_entry = (dma_entry *)((u8 *)pool_entry + sizeof(dma_entry));
            dma_entry *previous_entry = dma_start;
            while (previous_entry->next_entry != first_entry) {
                previous_entry = previous_entry->next_entry;
            }
            dma_latest = previous_entry;
            dma_latest->next_entry = NULL;
            dma_entry *Header_before = (dma_entry *)((u8 *)pool_entry - 0x1000);
            Header_before->next_entry = NULL;
            allocation.VirtualStart = (u64)pool_entry;
            allocation.NumberOfPages = 1;
            dma_metadata_pages--;
            dma_top -= 0x1000;
            dma_entries = (dma_metadata_pages + 1) * dma_limit;
            vfree(allocation);
        }

    }

    destroy_mapping(Base, pages, KernelPML4);
    flush_pages(Base, pages);

    spin_unlock(&dma_lock);
}




u64 dma_phys_to_virt(u64 phys) {
    u64 page_phys = phys & ~0xFFFULL;
    u64 offset = phys & 0xFFFULL;

    
    u64 i = DMA_BASE;
    while (i < (DMA_BASE + 0x10000000)) {
        PAGING_LOOKUP_DESCRIPTOR lookup = paging_lookup(i, KernelPML4);
        if (lookup.status != 0) {
           printf("paging: dma paging lookup failed\n");
           return 1;
        }
        
        if (lookup.physical_address == page_phys) 
           return i + offset;
        
        if (lookup.Page_Type == KB)
            i += 0x1000;
        else if (lookup.Page_Type == MB)
            i += 0x200000;
        else if (lookup.Page_Type == GB)
            i += 0x40000000;


    }
   
    return 1;
}


void flush_dma(void *ptr, u64 size) {
    u64 pages = (size + 4095) >> 12;
    flush_pages((u64)ptr, pages);
}


u64 vphys(void *buffer) {
    u64 offset = ((u64)buffer & 0xFFF);
    u64 page_addr = ((u64)buffer & ~0xFFF);

    PAGING_LOOKUP_DESCRIPTOR lookup = paging_lookup(page_addr, KernelPML4);
    if (lookup.status != 0)
        return 1;

    return (lookup.physical_address+offset);
}


void *dma_alloc(u64 size) {
    dma_ret alloc = allocate_dma(size);
    if (alloc.status != 0)
        return NULL;

    return (void *)alloc.virtual_address;
}



void dma_free(void *alloc) {
    free_dma((u64)alloc);
}