/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include <sys/syscall.h>
#include <sys/types.h>
#include <signal.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
/* Open a pidfd before inspecting identity: PID reuse must not signal
 * an unrelated process. Only the fixed SSH per-client executables. */
int main(int argc,char **argv){
    if(argc!=3||geteuid()!=0)return 2;
    char *end;errno=0;long pid=strtol(argv[1],&end,10);
    if(errno||*end||pid<=1||pid>INT_MAX)return 2;
    if(!*argv[2]||strspn(argv[2],"0123456789")!=strlen(argv[2]))return 2;
    int fd=(int)syscall(SYS_pidfd_open,(pid_t)pid,0);
    if(fd<0)return 1;
    char path[64],exe[PATH_MAX],buf[4096];
    snprintf(path,sizeof path,"/proc/%ld/exe",pid);
    ssize_t n=readlink(path,exe,sizeof exe-1);
    if(n<0){close(fd);return 1;}exe[n]=0;
    if(strcmp(exe,"/usr/lib/openssh/sshd-session")&&strcmp(exe,"/usr/lib/openssh/sshd-auth")&&strcmp(exe,"/usr/sbin/sshd")){close(fd);return 1;}
    snprintf(path,sizeof path,"/proc/%ld/stat",pid);
    FILE *f=fopen(path,"re");if(!f){close(fd);return 1;}
    char *line=fgets(buf,sizeof buf,f);fclose(f);
    char *p=line?strrchr(buf,')'):NULL;if(!p){close(fd);return 1;}
    char *save=NULL,*field=strtok_r(p+1," ",&save);
    for(int i=3;i<22&&field;i++)field=strtok_r(NULL," ",&save);
    if(!field||strcmp(field,argv[2])){close(fd);return 1;}
    /* Also refuse the listener even if called directly by root. */
    snprintf(path,sizeof path,"/proc/%ld/cmdline",pid);
    f=fopen(path,"re");if(!f){close(fd);return 1;}
    n=(ssize_t)fread(buf,1,sizeof buf-1,f);fclose(f);buf[n]=0;
    if((strncmp(buf,"sshd-session: ",14)&&strncmp(buf,"sshd-auth: ",11)&&strncmp(buf,"sshd: ",6))||
       strstr(buf,"[listener]")||(!strchr(buf,'@')&&!strstr(buf," [priv]")&&!strstr(buf," [net]")&&!strstr(buf," [preauth]"))){close(fd);return 1;}
    int rc=(int)syscall(SYS_pidfd_send_signal,fd,SIGTERM,NULL,0);close(fd);return rc==0?0:1;
}
