/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stdio.h>
#include "pb626-resume-contract.h"

int main(void)
{
    unsigned char record[PB626_CACHE_SIZE];
    assert(PB626_CACHE_BASE == 4U);
    assert(PB626_CACHE_SIZE == 12U);
    assert((PB626_RESUME_DIAG_TAG & 0x1fU) == 0);
    assert(PB626_DIAG_MAGIC_SEEN == 1);
    assert(PB626_DIAG_PAD_NOT_RETAINED == 8);
    assert(PB626_DIAG_HANDOFF_ATTEMPTED == 14);
    assert(PB626_DIAG_HANDOFF_RETURNED == 15);
    assert(PB626_DRAM_DENSITY * (PB626_DRAM_BUS_WIDTH / PB626_DRAM_IO_WIDTH) / 8 ==
           PB626_DRAM_BYTES / (1UL << 20));
    assert(pb626_resume_metadata_valid(0x40008000U, 0x305dU, 0));
    assert(pb626_resume_metadata_valid(0x4ffffffcU, 0x305dU, 0xfffffU));
    assert(!pb626_resume_metadata_valid(0x40007ffcU, 0x305dU, 0));
    assert(!pb626_resume_metadata_valid(0x50000000U, 0x305dU, 0));
    assert(!pb626_resume_metadata_valid(0x40008002U, 0x305dU, 0));
    /* Same capacity but x8 geometry: not the observed board. */
    assert(!pb626_resume_metadata_valid(0x40008000U, 0x3053U, 0));
    /* Factory script.bin describes a 512 MiB x8 configuration. */
    assert(!pb626_resume_metadata_valid(0x40008000U, 0x305bU, 0));
    for (unsigned int bit = 0; bit < 12; bit++)
        assert(!pb626_resume_metadata_valid(0x40008000U, 0x305dU ^ (1U << bit), 0));
    assert(!pb626_resume_metadata_valid(0x40008000U, 0x305dU, 0x100000U));
    pb626_cache_pack(record, 0x40012340U, PB626_DRAM_DCR, 0xabcdeU);
    assert(record[0] == 0 && record[6] == 0xde &&
           record[7] == 0xbc && record[8] == 0x0a);
    assert(!pb626_cache_valid(record, 0x40012340U));
    record[0] = PB626_CACHE_MAGIC;
    assert(pb626_cache_valid(record, 0x40012340U));
    assert(!pb626_cache_valid(record, 0));
    assert(!pb626_cache_valid(record, 0x40012344U));
    for (unsigned int byte = 2; byte < PB626_CACHE_SIZE; byte++)
        for (unsigned int bit = 0; bit < 8; bit++) {
            record[byte] ^= 1U << bit;
            assert(!pb626_cache_valid(record, 0x40012340U));
            record[byte] ^= 1U << bit;
        }
    record[0] = 0;
    assert(!pb626_cache_valid(record, 0x40012340U));
    puts("PB626 AXP209 resume record, geometry, pairing and corruption checks passed");
    return 0;
}
