#!/usr/bin/env python3
"""Retained-DRAM SPL path for the pinned Megi U-Boot tree.

References: the matching PB626 Linux AXP209 data-cache ABI and
Allwinner boot0 super-standby sequence. Never use this to patch the existing
hash-qualified binary. The resume SPL is compiled from source.
"""
from pathlib import Path
import sys
import os

resume_addr = int(os.environ.get("PB626_CPU_RESUME_PHYS", "0"), 0)
if resume_addr and not (0x40008000 <= resume_addr < 0x50000000 and resume_addr % 4 == 0):
    raise SystemExit("Invalid paired physical cpu_resume")

tree = Path(sys.argv[1])
p = tree / "arch/arm/mach-sunxi/dram_sun4i.c"
s = p.read_text()
contract = (Path(__file__).resolve().parent / "pb626-resume-contract.h").read_text()
contract += "\n#define PB626_CPU_RESUME_PHYS 0x%08xU\n" % resume_addr
destination = tree / "include/pb626-resume-contract.h"
if destination.exists() and destination.read_text() != contract:
    raise SystemExit("Refusing to overwrite a different resume contract")
destination.write_text(contract)

if "#include <pb626-led.h>" not in s:
    if s.count("#include <common.h>") != 1:
        raise SystemExit("Unknown DRAM include context")
    s = s.replace("#include <common.h>", "#include <common.h>\n#include <pb626-led.h>")
s = s.replace("#include <pb626-led.h>", "#include <pb626-led.h>\n#include <pb626-resume-contract.h>\n#include <i2c.h>")

def change(old, new):
    global s
    if s.count(old) != 1:
        raise SystemExit("Unknown DRAM source context: " + old[:70])
    s = s.replace(old, new)

change("static void mctl_setup_dram_clock(u32 clk, u32 mbus_clk)",
       "static void __attribute__((__noinline__, __noclone__)) mctl_setup_dram_clock(u32 clk, u32 mbus_clk)")
change("static unsigned long dramc_init_helper(struct dram_para *para)",
       "static unsigned long dramc_init_helper(struct dram_para *para,\n"
       "\t\t\t\t       bool retained, u32 saved_dcr, u32 saved_zq)")
change("\t/* setup DRAM relative clock */\n\tmctl_setup_dram_clock(para->clock, para->mbus_clock);\n\n"
       "\t/* Disable any pad power save control */\n\tmctl_disable_power_save();",
       "\t/* Resume has already enabled controller access while pads are held. */\n"
       "\tif (!retained) {\n\t\tmctl_setup_dram_clock(para->clock, para->mbus_clock);\n"
       "\t\tmctl_disable_power_save();\n\t}")
change("\treg_val |= DRAM_DCR_MODE(DRAM_DCR_MODE_INTERLEAVE);\n\twritel(reg_val, &dram->dcr);",
       "\treg_val |= DRAM_DCR_MODE(DRAM_DCR_MODE_INTERLEAVE);\n"
       "\tif (retained && saved_dcr != reg_val)\n\t\treturn 0;\n"
       "\twritel(reg_val, &dram->dcr);")
change("\tmctl_set_impedance(para->zq, para->odt_en);\n\n\tmctl_set_cke_delay();\n\n\tmctl_ddr3_reset();",
       "\tif (!retained)\n\t\tmctl_set_impedance(para->zq, para->odt_en);\n\n"
       "\tmctl_set_cke_delay();\n\n"
       "\t/* Do not assert DDR3 RESET on a retained image. */\n"
       "\tif (retained)\n\t\tsetbits_le32(&dram->mcr, DRAM_MCR_RESET);\n"
       "\telse\n\t\tmctl_ddr3_reset();")
change("\t/* initialize external DRAM */\n\tmctl_ddr3_initialize();\n\n\t/* scan read pipe value */",
       "\t/* Initialize the controller while external pads are still held. */\n"
       "\tmctl_ddr3_initialize();\n\n"
       "\tif (retained) {\n"
       "\t\t/* Vendor super-standby sequence: restore impedance, set\n"
       "\t\t * controller self-refresh before releasing pad hold, exit,\n"
       "\t\t * then issue refresh. Linux saved the DQS training area. */\n"
       "\t\twritel(0x17b00000 | (saved_zq & 0xfffff), &dram->zqcr0);\n"
       "\t\tclrsetbits_le32(&dram->dcr, 0x1fU << 27, 0x12U << 27);\n"
       "\t\tawait_bits_clear(&dram->dcr, 1U << 31);\n\t\tudelay(20);\n"
       "\t\tmctl_disable_power_save();\n"
       "\t\tawait_bits_clear(&dram->ppwrsctl, 1);\n"
       "\t\tclrsetbits_le32(&dram->dcr, 0x1fU << 27, 0x17U << 27);\n"
       "\t\tawait_bits_clear(&dram->dcr, 1U << 31);\n\t\tudelay(20);\n"
       "\t\tclrsetbits_le32(&dram->dcr, 0x1fU << 27, 0x13U << 27);\n"
       "\t\tawait_bits_clear(&dram->dcr, 1U << 31);\n\t\tudelay(20);\n\t}\n\n"
       "\t/* scan read pipe value */")
change("\treturn get_ram_size((long *)PHYS_SDRAM_0, PHYS_SDRAM_0_SIZE);",
       "\t/* get_ram_size probes and writes arbitrary RAM: forbidden on resume. */\n"
       "\tif (retained)\n\t\treturn 256UL << 20;\n"
       "\treturn get_ram_size((long *)PHYS_SDRAM_0, PHYS_SDRAM_0_SIZE);")
change("unsigned long dramc_init(struct dram_para *para)\n{", r'''
/* PB626 native AXP209 record. Legacy I2C is initialized by board_init_f. */
#define PB626_WDOG_CTL ((void *)0x01c20c90U)
#define PB626_WDOG_MODE ((void *)0x01c20c94U)

static int pb626_cache_read_byte(unsigned int reg, u8 *val)
{
	return i2c_read(0x34, reg, 1, val, 1);
}

static int pb626_cache_write_byte(unsigned int reg, u8 val)
{
	u8 check;
	return i2c_write(0x34, reg, 1, &val, 1) ||
	       pb626_cache_read_byte(reg, &check) || check != val;
}

static void pb626_resume_diag(unsigned int code)
{
	pb626_cache_write_byte(PB626_CACHE_DIAG, PB626_RESUME_DIAG_TAG | code);
}

static void pb626_resume_watchdog(void)
{
	/* sunxi_wdt: interval 8 = 10 s; enable reset and watchdog. */
	writel((8U << 3) | 3U, PB626_WDOG_MODE);
	writel((0x0a57U << 1) | 1U, PB626_WDOG_CTL);
}

static void __attribute__((noreturn)) pb626_resume_failed(unsigned int code)
{
	/* Show the reason once, then the already-armed watchdog cold-resets. */
	pb626_led_error(code);
}

void __attribute__((__noinline__, __noclone__)) pb626_try_resume(struct dram_para *para)
{
	struct sunxi_dram_reg *dram = (void *)SUNXI_DRAMC_BASE;
	u32 addr, dcr, zq, sctlr;
	u8 record[PB626_CACHE_SIZE];
	unsigned int i;

	/* Menu/FEL has priority; FEL uploads do not consume the record. */
	if (readl((void *)4) != 0x4e4f4765U ||
	    readl((void *)8) != 0x3054422eU)
		return;
	if (pb626_cache_read_byte(PB626_CACHE_BASE, &record[0]))
		return;
	if (record[0] != PB626_CACHE_MAGIC) {
		u8 diag;
		if (!pb626_cache_read_byte(PB626_CACHE_DIAG, &diag) &&
		    diag == (PB626_RESUME_DIAG_TAG | PB626_DIAG_KERNEL_ARMED))
			pb626_resume_diag(PB626_DIAG_MARKER_MISSING);
		return;
	}

	/* Consume and verify before any destructive fallback or retry. */
	if (pb626_cache_write_byte(PB626_CACHE_BASE, 0)) {
		pb626_resume_diag(PB626_DIAG_CACHE_IO);
		return;
	}
	pb626_resume_diag(PB626_DIAG_MAGIC_SEEN);
	for (i = 2; i < PB626_CACHE_SIZE; i++) {
		if (pb626_cache_read_byte(PB626_CACHE_BASE + i, &record[i])) {
			pb626_resume_diag(PB626_DIAG_CACHE_IO);
			return;
		}
	}
	if (!pb626_cache_valid(record, PB626_CPU_RESUME_PHYS)) {
		pb626_resume_diag(PB626_DIAG_BAD_RECORD);
		return;
	}
	addr = pb626_cache_address(record);
	dcr = pb626_cache_dcr(record);
	zq = pb626_cache_zq(record);

	/* Validate the exact observed geometry before touching DRAM state. */
	if (dcr != (DRAM_DCR_TYPE_DDR3 |
		    DRAM_DCR_IO_WIDTH(PB626_DRAM_IO_WIDTH >> 3) |
		    DRAM_DCR_CHIP_DENSITY(3) |
		    DRAM_DCR_BUS_WIDTH((PB626_DRAM_BUS_WIDTH >> 3) - 1) |
		    DRAM_DCR_CMD_RANK_ALL |
		    DRAM_DCR_MODE(DRAM_DCR_MODE_INTERLEAVE))) {
		pb626_resume_diag(PB626_DIAG_BAD_DCR_MODE);
		return;
	}

	/* Arm before clock setup: retained-state recovery must never hang
	 * without the cold-reset escape. Linux stops it on successful resume. */
	pb626_resume_watchdog();
	mctl_setup_dram_clock(para->clock, para->mbus_clock);
	if (!(readl(&dram->ppwrsctl) & 1U)) {
		pb626_resume_diag(PB626_DIAG_PAD_NOT_RETAINED);
		writel(0, PB626_WDOG_MODE);
		return;
	}
	pb626_resume_diag(PB626_DIAG_PAD_RETAINED);

	/* No relocation or RAM size probing after this point. */
	para->io_width = PB626_DRAM_IO_WIDTH;
	para->bus_width = PB626_DRAM_BUS_WIDTH;
	para->density = PB626_DRAM_DENSITY;
	pb626_resume_diag(PB626_DIAG_DRAM_RESTORE_STARTED);
	if (dramc_init_helper(para, true, dcr, zq) != PB626_DRAM_BYTES) {
		pb626_resume_diag(PB626_DIAG_DRAM_RESTORE_FAILED);
		pb626_resume_failed(PB626_ERR_RESUME_DRAM);
	}
	pb626_resume_diag(PB626_DIAG_DRAM_RESTORE_OK);

	asm volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(sctlr));
	if (sctlr & 5U) {
		pb626_resume_diag(PB626_DIAG_CPU_STATE_INVALID);
		pb626_resume_failed(PB626_ERR_RESUME_CPU_STATE);
	}
	sctlr &= ~0x1800U;
	pb626_resume_diag(PB626_DIAG_HANDOFF_ATTEMPTED);
	asm volatile("cpsid if\n"
		     "mcr p15, 0, %0, c1, c0, 0\n"
		     "mov r0, #0\n"
		     "mcr p15, 0, r0, c7, c5, 0\n"
		     "mcr p15, 0, r0, c7, c5, 6\n"
		     "dsb sy\nisb sy\n"
		     "bx %1\n"
		     : : "r"(sctlr), "r"(addr) : "r0", "memory");
	pb626_resume_diag(PB626_DIAG_HANDOFF_RETURNED);
	pb626_resume_failed(PB626_ERR_RESUME_CPU_STATE);
}

unsigned long dramc_init(struct dram_para *para)
{''')
change("\tif (!para)\n\t\treturn 0;\n\n\t/* if everything is known", 
       "\tif (!para)\n\t\treturn 0;\n\n"
       "\tpb626_led_boot_start(~readl((void *)0x01c20c18U));\n\n\t/* if everything is known")
s = s.replace("dramc_init_helper(para)", "dramc_init_helper(para, false, 0, 0)")
p.write_text(s)
# Resume SPL must not animate PE8 before choosing the cold path.
board = tree / "arch/arm/mach-sunxi/board.c"
board_text = board.read_text()
early = "#ifdef CONFIG_SPL_BUILD\n\tpb626_led_boot_start(~readl((void *)0x01c20c18U));\n#endif"
if board_text.count(early) != 1:
    raise SystemExit("Unknown early LED call")
board.write_text(board_text.replace(early, ""))

# Check retention after board_init_f initializes I2C, but BEFORE the cold
# AXP209 initialization masks IRQs, changes GPIO modes and sets rail voltages.
# The board's statically initialized DRAM parameters live in SPL SRAM.
wrapper = tree / "board/sunxi/dram_sun5i_auto.c"
w = wrapper.read_text()
anchor = "unsigned long sunxi_dram_init(void)\n{\n\treturn dramc_init(&dram_para);\n}"
if w.count(anchor) != 1:
    raise SystemExit("Unknown sun5i DRAM parameter wrapper")
wrapper.write_text(w.replace(anchor,
    "extern void pb626_try_resume(struct dram_para *para);\n"
    "void pb626_board_try_resume(void)\n{\n\tpb626_try_resume(&dram_para);\n}\n\n" + anchor))
board = tree / "board/sunxi/board.c"
b = board.read_text()
anchor = "void sunxi_board_init(void)\n{\n\tint power_failed = 0;\n"
if b.count(anchor) != 1:
    raise SystemExit("Unknown sunxi cold PMIC initialization context")
board.write_text(b.replace(anchor,
    "extern void pb626_board_try_resume(void);\n\n" + anchor +
    "\n\tpb626_board_try_resume();\n"))

# Only the paired native raw entry consumes this register handoff. Older
# kernels ignore it, and FEL and the retained-DRAM path never reach this jump.
spl = tree / "common/spl/spl.c"
s = spl.read_text()
anchor = '\timage_entry();'
if s.count(anchor) != 1:
    raise SystemExit("Unknown native SPL image handoff")
s = s.replace("#include <spl.h>", "#include <spl.h>\n#include <i2c.h>", 1)
spl.write_text(s.replace(anchor, r'''	/* pack-kernel.py wraps the native entry as U-Boot firmware. */
	if (spl_image->os == IH_OS_U_BOOT && spl_image->entry_point == 0x40008000) {
		u8 source, cache;

		/* AXP209 input status: external startup and live ACIN or VBUS.
		 * Data cache 0 retains the Linux warm-reboot marker. */
		if (!i2c_read(0x34, 0x00, 1, &source, 1) &&
		    (source & 1) && (source & 0xa0) &&
		    !i2c_read(0x34, 0x04, 1, &cache, 1) && cache != 0x62) {
			typedef void __noreturn (*charge_entry_t)(u32, u32);

			((charge_entry_t)spl_image->entry_point)(0x50424348U,
							      ~0x50424348U);
		}
	}
	image_entry();'''))
