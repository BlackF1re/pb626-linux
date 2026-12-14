#!/usr/bin/env python3
"""Run the patched driver's real charge-current setters with a mock regmap.

Host/build test only: never run on a reader or write PMIC registers.
"""
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile

source = (Path(sys.argv[1]) / "drivers/power/supply/axp20x_battery.c").read_text()


def function(name):
    start = re.search(r"^static int " + name + r"\(", source, re.M).start()
    end = source.index("\n}", start) + 2
    return source[start:end]


# Exercise actual patched function bodies, not a duplicated policy model.
program = r"""
#include <assert.h>
#include <stdbool.h>
#include <errno.h>
#include <stdio.h>
#define AXP20X_CHRG_CTRL1 0x33
#define AXP20X_CHRG_CTRL1_TGT_CURR 15
#define dev_warn(...) ((void)0)
struct axp_data { int ccc_offset, ccc_scale; };
struct axp20x_batt_ps {
    unsigned int max_ccc, board_ccc_limit;
    const struct axp_data *data;
    void *regmap;
    void *dev;
};
static int reg, writes;
static int regmap_update_bits(void *map, unsigned int address,
                              unsigned int mask, unsigned int value)
{
    assert(address == AXP20X_CHRG_CTRL1);
    reg = (reg & ~mask) | (value & mask);
    writes++;
    return 0;
}
static int axp20x_get_constant_charge_current(struct axp20x_batt_ps *b, int *v)
{
    *v = (reg & 15) * b->data->ccc_scale + b->data->ccc_offset;
    return 0;
}
""" + function("pb626_charge_ceiling") + "\n" + function("axp20x_set_constant_charge_current") + "\n" + function("axp20x_set_max_constant_charge_current") + r"""
int main(void)
{
    const struct axp_data d = {300000, 100000};
    struct axp20x_batt_ps b = {.max_ccc=300000,.board_ccc_limit=300000,.data=&d};
    reg = 0xa5;
    assert(!axp20x_set_constant_charge_current(&b,300000));
    assert(reg==0xa0 && writes==1);
    const int invalid[] = {-1,0,200000,299999,300001,400000,1800000,2147483647};
    for (unsigned i=0;i<sizeof invalid/sizeof invalid[0];i++) {
        assert(axp20x_set_constant_charge_current(&b,invalid[i])==-EINVAL);
        assert(axp20x_set_max_constant_charge_current(&b,invalid[i])==-EINVAL);
        assert(b.max_ccc==300000 && reg==0xa0 && writes==1);
    }
    assert(!axp20x_set_max_constant_charge_current(&b,300000));
    /* Even an accidental higher software max cannot override the board cap. */
    b.max_ccc=1800000;
    assert(axp20x_set_constant_charge_current(&b,400000)==-EINVAL);
    assert(!axp20x_set_max_constant_charge_current(&b,300000));
    assert(b.max_ccc==300000);
    /* An explicitly qualified board description may select 500 mA.
     * A missing or unsupported description must fall back to 300 mA. */
    assert(pb626_charge_ceiling(0)==300000);
    assert(pb626_charge_ceiling(300000)==300000);
    assert(pb626_charge_ceiling(400000)==400000);
    assert(pb626_charge_ceiling(500000)==500000);
    assert(pb626_charge_ceiling(450000)==300000);
    assert(pb626_charge_ceiling(600000)==300000);
    assert(pb626_charge_ceiling(1800000)==300000);
    b.board_ccc_limit=pb626_charge_ceiling(500000);
    assert(!axp20x_set_max_constant_charge_current(&b,500000));
    assert(!axp20x_set_constant_charge_current(&b,500000));
    assert(reg==0xa2);
    assert(axp20x_set_constant_charge_current(&b,600000)==-EINVAL);
    assert(axp20x_set_max_constant_charge_current(&b,600000)==-EINVAL);
    /* Other AXP boards keep their existing programmable range. */
    b.board_ccc_limit=0;
    assert(!axp20x_set_max_constant_charge_current(&b,700000));
    assert(!axp20x_set_constant_charge_current(&b,700000));
    assert(reg==0xa4);
    puts("PB626 charge ceiling: real driver setters and regmap isolation OK");
    return 0;
}
"""
with tempfile.TemporaryDirectory() as temp:
    c = Path(temp) / "test.c"
    exe = Path(temp) / "test"
    c.write_text(program)
    subprocess.run([os.environ.get("HOSTCC", "cc"), "-std=c11", "-O2",
                    str(c), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)

# Check the physical-board scope and ordering of the initialization guard.
probe = function("axp20x_power_probe")
assert 'of_machine_is_compatible("pocketbook,touch-lux-3")' in probe
assert probe.index("board_ccc_limit = pb626_charge_ceiling(ceiling)") < probe.index("devm_power_supply_register")
assert 'of_parse_phandle(dev->of_node, "monitored-battery", 0)' in probe
assert '"constant-charge-current-max-microamp"' in probe
assert "current_cc != axp20x_batt->board_ccc_limit" in probe
assert "ccc = axp_batt->board_ccc_limit;" in source
print("PB626 charge ceiling: probe scope, early programming and verification OK")
