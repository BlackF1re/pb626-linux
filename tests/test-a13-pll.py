#!/usr/bin/env python3
"""Host regression: compile the pinned kernel's actual NKMP search, then
round-trip the A13 CPU PLL register fields for every native OPP.
This is not a hardware/transition or voltage qualification."""
import pathlib
import re
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1])
ccu = root / "drivers/clk/sunxi-ng"
desc = (ccu / "ccu-sun5i.c").read_text().split("static struct ccu_nkmp pll_core_clk = {", 1)[1].split("};", 1)[0]
n = re.search(r"\.n\s*=\s*_SUNXI_CCU_MULT_OFFSET_MIN_MAX\((\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\)", desc)
assert n, "CPU PLL N must have an explicit bound"
shift, width, offset, minimum, maximum = map(int, n.groups())
assert (shift, width, offset, minimum, maximum) == (8, 5, 0, 1, 31)
assert re.search(r"\.k\s*=\s*_SUNXI_CCU_MULT\(4, 2\)", desc)
assert re.search(r"\.m\s*=\s*_SUNXI_CCU_DIV\(0, 2\)", desc)
assert re.search(r"\.p\s*=\s*_SUNXI_CCU_DIV\(16, 2\)", desc)
source = (ccu / "ccu_nkmp.c").read_text()
model = source[source.index("struct _ccu_nkmp {"):source.index("static void ccu_nkmp_disable(")]
dt = (pathlib.Path(__file__).resolve().parents[1] / "board/megi/elan-emmc-native.fragment").read_text()
opps = sorted(int(f) * 1000 for f, v in re.findall(r"<(\d+) (\d+)>", dt.split("operating-points =", 1)[1]))
assert len(opps) == 18 and len(set(opps)) == 18
preamble = r"""
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <assert.h>
typedef uint64_t u64;
#define min(a,b) ((a)<(b)?(a):(b))
#define min_t(type,a,b) min((type)(a),(type)(b))
#define do_div(n,b) ({ unsigned long rem = (n)%(b); (n)/=(b); rem; })
"""
main = r"""
static struct _ccu_nkmp limits(unsigned long max_n)
{
    return (struct _ccu_nkmp){.min_n=1,.max_n=max_n,.min_k=1,.max_k=4,
        .min_m=1,.max_m=4,.min_p=1,.max_p=8,.max_nk=UINT_MAX,
        .max_p_rate=UINT_MAX};
}
int main(void)
{
    const unsigned long rates[] = { RATES };
    struct _ccu_nkmp old = limits(32);
    assert(ccu_nkmp_find_best(24000000,768000000,&old)==768000000);
    assert(old.n==32 && old.k==1 && (old.n & 31)==0);
    for (unsigned i=0; i<sizeof(rates)/sizeof(rates[0]); i++) {
        struct _ccu_nkmp a=limits(MAXIMUM), b=limits(32);
        unsigned long f=rates[i], r=ccu_nkmp_find_best(24000000,f,&a);
        assert(r==f && a.n>=1 && a.n<=31 && a.k>=1 && a.k<=4);
        assert(a.m>=1 && a.m<=4 && (a.p==1 || a.p==2 || a.p==4 || a.p==8));
        unsigned long pbits=a.p==1?0:a.p==2?1:a.p==4?2:3;
        unsigned long reg=((a.n & 31)<<8)|(((a.k-1)&3)<<4)|((a.m-1)&3)|(pbits<<16);
        unsigned long n=(reg>>8)&31, k=((reg>>4)&3)+1, m=(reg&3)+1, p=1UL<<((reg>>16)&3);
        assert(n && ccu_nkmp_calc_rate(24000000,n,k,m,p)==f);
        if(f==768000000) assert(a.n==16 && a.k==2 && a.m==1 && a.p==1);
        else {
            assert(ccu_nkmp_find_best(24000000,f,&b)==f);
            assert(a.n==b.n && a.k==b.k && a.m==b.m && a.p==b.p);
        }
        printf("%lu Hz: N=%lu K=%lu M=%lu P=%lu register=%#lx\n",f,n,k,m,p,reg);
    }
    puts("PASS: all 18 CPU PLL rates encode and decode exactly; only 768 MHz selection changes");
}
"""
main = main.replace("RATES", ",".join(map(str, opps))).replace("MAXIMUM", str(maximum))
with tempfile.TemporaryDirectory() as d:
    path = pathlib.Path(d)
    (path / "test.c").write_text(preamble + model + main)
    subprocess.run(["cc", "-std=gnu11", "-O2", "-Wall", "-Wextra", "-Werror",
                    str(path / "test.c"), "-o", str(path / "test")], check=True)
    subprocess.run([str(path / "test")], check=True)
