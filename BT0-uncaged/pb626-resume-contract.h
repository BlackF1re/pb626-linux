/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_RESUME_CONTRACT_H
#define PB626_RESUME_CONTRACT_H

/* Factory BT0 contains one 2048 Mbit x16 DDR3 device on a 16-bit bus,
 * not the 512 MiB x8 geometry in script.bin. DCR bits 0..11 encode
 * type, I/O width, density, bus and rank. The source-specific high
 * bits are checked separately by the SPL. */
#define PB626_DRAM_IO_WIDTH 16U
#define PB626_DRAM_BUS_WIDTH 16U
#define PB626_DRAM_DENSITY 2048U
#define PB626_DRAM_BYTES (256UL << 20)
#define PB626_DRAM_GEOMETRY 0x05dU
#define PB626_DRAM_GEOMETRY_MASK 0xfffU

/* AXP209 data cache 0x04..0x0f; one-shot record.
 * 04: commit, 05: diag, 06..09: address, 0a..0c: factory ZQ order,
 * 0d..0e: normalized DCR, 0f: CRC-8/ATM over 06..0e. */
#define PB626_CACHE_BASE 0x04U
#define PB626_CACHE_SIZE 12U
#define PB626_CACHE_MAGIC 0xa7U
#define PB626_CACHE_DIAG 0x05U
#define PB626_RESUME_DIAG_TAG 0x80U
#define PB626_RESUME_DIAG_MASK 0xe0U
#define PB626_DRAM_DCR 0x305dU

enum pb626_resume_diag_code {
    PB626_DIAG_MAGIC_SEEN = 1,
    PB626_DIAG_BAD_SPL_HEADER = 2,
    PB626_DIAG_BAD_RESUME_ADDRESS = 3,
    PB626_DIAG_BAD_DRAM_GEOMETRY = 4,
    PB626_DIAG_BAD_ZQ = 5,
    PB626_DIAG_BAD_METADATA = 6,
    PB626_DIAG_BAD_DCR_MODE = 7,
    PB626_DIAG_PAD_NOT_RETAINED = 8,
    PB626_DIAG_PAD_RETAINED = 9,
    PB626_DIAG_DRAM_RESTORE_STARTED = 10,
    PB626_DIAG_DRAM_RESTORE_FAILED = 11,
    PB626_DIAG_DRAM_RESTORE_OK = 12,
    PB626_DIAG_CPU_STATE_INVALID = 13,
    PB626_DIAG_HANDOFF_ATTEMPTED = 14,
    PB626_DIAG_HANDOFF_RETURNED = 15,
    PB626_DIAG_KERNEL_PREPARE = 16,
    PB626_DIAG_KERNEL_ARMED = 17,
    PB626_DIAG_KERNEL_ABORT = 18,
    PB626_DIAG_MARKER_MISSING = 19,
    PB626_DIAG_BAD_RECORD = 20,
    PB626_DIAG_CACHE_IO = 21,
};

static inline int pb626_resume_metadata_valid(unsigned int addr,
                                              unsigned int dcr,
                                              unsigned int zq)
{
    return addr >= 0x40008000U && addr < 0x50000000U &&
           !(addr & 3U) && dcr == PB626_DRAM_DCR &&
           zq <= 0xfffffU;
}
static inline unsigned char pb626_cache_crc(const unsigned char *p)
{
    unsigned int i, bit;
    unsigned char crc = 0;
    for (i = 2; i < 11; i++) {
        crc ^= p[i];
        for (bit = 0; bit < 8; bit++)
            crc = (crc << 1) ^ ((crc & 0x80) ? 0x07 : 0);
    }
    return crc;
}

static inline void pb626_cache_pack(unsigned char *p, unsigned int addr,
                                    unsigned int dcr, unsigned int zq)
{
    unsigned int i;
    p[0] = 0;
    p[1] = PB626_RESUME_DIAG_TAG | PB626_DIAG_KERNEL_PREPARE;
    for (i = 0; i < 4; i++)
        p[2+i] = addr >> (8*i);
    for (i = 0; i < 3; i++)
        p[6+i] = zq >> (8*i);
    p[9] = dcr;
    p[10] = dcr >> 8;
    p[11] = pb626_cache_crc(p);
}

static inline unsigned int pb626_cache_address(const unsigned char *p)
{
    return (unsigned int)p[2] | ((unsigned int)p[3] << 8) |
           ((unsigned int)p[4] << 16) | ((unsigned int)p[5] << 24);
}

static inline unsigned int pb626_cache_zq(const unsigned char *p)
{
    return (unsigned int)p[6] | ((unsigned int)p[7] << 8) |
           ((unsigned int)p[8] << 16);
}

static inline unsigned int pb626_cache_dcr(const unsigned char *p)
{
    return (unsigned int)p[9] | ((unsigned int)p[10] << 8);
}

static inline int pb626_cache_valid(const unsigned char *p,
                                   unsigned int expected_addr)
{
    return p[0] == PB626_CACHE_MAGIC && expected_addr &&
           pb626_cache_address(p) == expected_addr &&
           p[11] == pb626_cache_crc(p) &&
           pb626_resume_metadata_valid(pb626_cache_address(p),
                                      pb626_cache_dcr(p), pb626_cache_zq(p));
}
#endif
