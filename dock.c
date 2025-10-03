#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <sched.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>
#include <sys/mount.h>
#include <sys/stat.h>

#define STACK_SIZE (1024 * 1024)
static char child_stack[STACK_SIZE];

void sysvar(char *fmt,...){
    char cmd[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(cmd,sizeof(cmd)-1,fmt,args);
    va_end(args);
    
    system(cmd);
}

static int write_filef(const char *path_fmt,pid_t pid,const char *content_fmt,...) {
    char path[256];
    char buf[256];

    int n = snprintf(path, sizeof(path), path_fmt, pid);
    if (n < 0 || n >= (int)sizeof(path)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    va_list ap;
    va_start(ap, content_fmt);
    n = vsnprintf(buf, sizeof(buf), content_fmt, ap);
    va_end(ap);
    if (n < 0 || n >= (int)sizeof(buf)) {
        errno = EOVERFLOW;
        return -1;
    }

    int fd = open(path, O_WRONLY);
    if (fd < 0) return -1;

    ssize_t w = write(fd, buf, strlen(buf));
    int saved = errno;
    close(fd);
    if (w != (ssize_t)strlen(buf)) { errno = saved ? saved : EIO; return -1; }
    return 0;
}

void netinterface(char *interface,char *ip,int subnet_mask){
    sysvar("ip link set lo up");
    sysvar("ip addr add %s/%d dev %s",ip,subnet_mask,interface);
    sysvar("ip link set %s up",interface);
}

void removeinterface(char *interface){
    sysvar("ip link del %s >/dev/null 2>&1",interface);
}

int child(void *arg){
    sleep(1);
    sethostname(arg,strlen(arg));
    if(chroot("./dockfs") != 0){
        perror("chroot():");
        return 1;
    }
    if(chdir("/") != 0){
        perror("chdir():");
        return 1;
    }
    if(mount("proc","/proc","proc",0,NULL) != 0){
        perror("mount():");
        return 1;
    }

    netinterface("veth1","10.0.0.2",24);

    execl("/bin/sh","/bin/sh",NULL);
    return 1;
}

int main(int argc,char *argv[]){
    char *container;
    if(argc >= 2){
        container = argv[1];
    }
    else{
        container = strdup("demo-container");
    }

    int flags = CLONE_NEWUSER | CLONE_NEWNS | CLONE_NEWCGROUP | CLONE_NEWIPC | CLONE_NEWNET | CLONE_NEWPID | CLONE_NEWUTS | SIGCHLD;
    pid_t pid = clone(child,child_stack + STACK_SIZE,flags,container);
    if(pid < 0){
        perror("clone():");
        return 1;
    }

    write_filef("/proc/%d/setgroups", pid, "deny\n");
    write_filef("/proc/%d/uid_map",   pid, "0 %d 1\n", getuid());
    write_filef("/proc/%d/gid_map",   pid, "0 %d 1\n", getgid());

    printf("Container PID (in parent process): %d",pid);

    mkdir("/sys/fs/cgroup/pids/demo-container",0755);
    FILE* f = fopen("/sys/fs/cgroup/pids/demo-container/pids.max","w");
    if(f){
        fprintf(f,"5");
        fclose(f);
    }

    f = fopen("/sys/fs/cgroup/pids/demo-container/cgroup.procs","w");
    if(f){
        fprintf(f,"%d",pid);
        fclose(f);
    }


    removeinterface("veth0");
    system("ip link add veth0 type veth peer name veth1");
    sysvar("ip link set %s netns %d","veth1",pid);
    netinterface("veth0","10.0.0.1",24);
    

    waitpid(pid,NULL,0);
    removeinterface("veth0");
    printf("Container terminated.");
    return 0;
}