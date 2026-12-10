/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include <crypt.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdbool.h>
#define STORE "/var/lib/pb626/remote-policy/rdp-password"
static bool secret(char out[129]){
    size_t n=0;int c;
    while((c=fgetc(stdin))!=EOF&&c!='\n'){
        if(n>=128||c<32||c==127)return false;
        out[n++]=(char)c;
    }
    out[n]=0;
    return c=='\n'&&fgetc(stdin)==EOF&&n>=8;
}
static bool load(char hash[256]){
    int fd=open(STORE,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if(fd<0)return false;
    struct stat st;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=0||(st.st_mode&077)||st.st_nlink!=1||st.st_size<5||st.st_size>255){close(fd);return false;}
    ssize_t n=read(fd,hash,255);close(fd);
    if(n!=st.st_size||hash[n-1]!='\n'||memchr(hash,0,(size_t)n))return false;
    hash[n-1]=0;
    return !strncmp(hash,"$y$",3)&&!strchr(hash,'\n');
}
static bool store(const char *hash){
    char path[]="/var/lib/pb626/remote-policy/.rdp-password.XXXXXX";
    int fd=mkstemp(path);if(fd<0)return false;
    size_t n=strlen(hash);bool ok=write(fd,hash,n)==(ssize_t)n&&write(fd,"\n",1)==1&&fsync(fd)==0;
    if(close(fd))ok=false;
    if(ok)ok=rename(path,STORE)==0;
    if(!ok)unlink(path);
    return ok;
}
int main(int argc,char **argv){
    if(argc!=2||geteuid()!=0)return 2;
    umask(077);
    char hash[256]={0},pass[129]={0},salt[CRYPT_GENSALT_OUTPUT_SIZE]={0},random[16];
    int rc=1;
    if(!strcmp(argv[1],"ready"))return load(hash)?0:1;
    if(!strcmp(argv[1],"clear"))return unlink(STORE)==0||errno==ENOENT?0:1;
    if(strcmp(argv[1],"verify")&&strcmp(argv[1],"set"))return 2;
    if(!secret(pass))goto done;
    struct crypt_data *data=calloc(1,sizeof *data);
    if(!data)goto done;
    if(!strcmp(argv[1],"set")){
        if(getrandom(random,sizeof random,0)==(ssize_t)sizeof random&&crypt_gensalt_rn("$y$",0,(char *)random,sizeof random,salt,sizeof salt)){
            const char *v=crypt_r(pass,salt,data);
            if(v&&!strncmp(v,"$y$",3)&&store(v))rc=0;
        }
    }else if(load(hash)){
        const char *v=crypt_r(pass,hash,data);
        if(v&&strlen(v)==strlen(hash)){
            unsigned diff=0;
            for(size_t i=0;hash[i];i++)diff|=(unsigned char)v[i]^(unsigned char)hash[i];
            if(!diff)rc=0;
        }
    }
    explicit_bzero(data,sizeof *data);free(data);
done:
    explicit_bzero(pass,sizeof pass);explicit_bzero(hash,sizeof hash);explicit_bzero(salt,sizeof salt);explicit_bzero(random,sizeof random);
    return rc;
}
