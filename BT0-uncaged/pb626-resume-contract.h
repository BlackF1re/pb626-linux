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

/* RTC GP4 is reserved for resume diagnostics; GP0..GP3 are the Linux ABI. */
#define PB626_RESUME_DIAG_GP 4U
#define PB626_RESUME_DIAG_TAG 0x50425200U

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
};

static inline int pb626_resume_metadata_valid(unsigned int addr,
                                              unsigned int dcr,
                                              unsigned int zq)
{
    return addr >= 0x40008000U && addr < 0x50000000U &&
           !(addr & 3U) && (dcr & PB626_DRAM_GEOMETRY_MASK) == PB626_DRAM_GEOMETRY &&
           zq <= 0xfffffU;
}
#endif
