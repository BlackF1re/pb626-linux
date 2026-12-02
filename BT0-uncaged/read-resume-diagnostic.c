/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>
static const char *const codes[32]={
    [1] = "resume magic observed",
    [2] = "SPL header mismatch / FEL image",
    [3] = "cpu_resume address out of range or unaligned",
    [4] = "DRAM geometry mismatch",
    [5] = "saved ZQ value out of range",
    [6] = "resume metadata rejected",
    [7] = "DCR command/rank geometry mismatch",
    [8] = "DRAM pad retention flag was not set; SPL fell back to cold boot",
    [9] = "DRAM pad retention confirmed",
    [10] = "DRAM controller restore and DQS training started",
    [11] = "DRAM restore/training failed; watchdog recovery follows",
    [12] = "DRAM restore/training completed",
    [13] = "CPU resume state was invalid; watchdog recovery follows",
    [14] = "SPL reached the cpu_resume handoff",
    [15] = "cpu_resume unexpectedly returned to SPL",
    [16] = "kernel preparing unarmed record",
    [17] = "kernel committed resume record; SPL progress not recorded",
    [18] = "kernel aborted suspend and invalidated record",
    [19] = "SPL found no committed record after kernel arm",
    [20] = "PMIC record CRC, geometry or paired address rejected",
    [21] = "SPL PMIC cache read or consume failed",
};
int main(void){
    FILE *f=fopen("/sys/bus/i2c/devices/0-0034/pb626_resume_diag","r");
    char buf[128],*end;long value;
    if(!f){perror("AXP209 resume diagnostic unavailable");return 2;}
    if(!fgets(buf,sizeof buf,f)){fclose(f);fputs("AXP209 resume diagnostic unavailable\n",stderr);return 2;}
    fclose(f);errno=0;value=strtol(buf,&end,0);
    if(errno||end==buf){fputs("Invalid AXP209 diagnostic\n",stderr);return 2;}
    while(isspace((unsigned char)*end))end++;
    if(*end){fputs("Invalid AXP209 diagnostic\n",stderr);return 2;}
    printf("AXP209 resume diagnostic: 0x%02lx\n",(unsigned long)value);
    if(value<0||value>255||(value&0xe0)!=0x80){puts("No PB626 resume diagnostic marker is present.");return 1;}
    int code=(int)value&31;printf("Resume diagnostic %d: %s\n",code,codes[code]?codes[code]:"unknown diagnostic code");return 0;
}
