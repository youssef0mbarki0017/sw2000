/* Simulate the SW20 in a private file and pipe. Never open real device nodes. */
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>
static int sim_open(const char*,int);
static int sim_ioctl(int,unsigned long,void*);
static int sim_poll(struct pollfd*,nfds_t,int);
#define open sim_open
#define ioctl sim_ioctl
#define poll sim_poll
#define main nexus_main
#include "../src/nexus.c"
#undef main
#undef poll
#undef ioctl
#undef open
#include <assert.h>
static int pipefd[2],offset,step;
static FILE *mem;
static int sim_open(const char *path,int flags){
    if(!strcmp(path,"/proc/1/cmdline"))return open(path,flags);
    if(!strcmp(path,"/dev/graphics/fb0"))return dup(fileno(mem));
    if(!strcmp(path,"/dev/input/event2"))return dup(pipefd[0]);
    errno=ENOENT;return -1;
}
static int sim_ioctl(int fd,unsigned long cmd,void *arg){
    (void)fd;
    if(cmd==FBIOGET_FSCREENINFO)
        *(struct fb_fix_screeninfo*)arg=(struct fb_fix_screeninfo){.line_length=1024,.smem_len=720*1024};
    else if(cmd==FBIOGET_VSCREENINFO)
        *(struct fb_var_screeninfo*)arg=(struct fb_var_screeninfo){.xres=W,.yres=H,.xres_virtual=256,.yres_virtual=720,.yoffset=offset,.bits_per_pixel=32,.red={16,8,0},.green={8,8,0},.blue={0,8,0},.transp={24,8,0}};
    else if(cmd==EVIOCGNAME(128))strcpy(arg,"mtk-tpd");
    else if(cmd==EVIOCGABS(ABS_MT_POSITION_X)||cmd==EVIOCGABS(ABS_MT_POSITION_Y))
        *(struct input_absinfo*)arg=(struct input_absinfo){.maximum=240};
    else return -1;
    return 0;
}
static int sim_poll(struct pollfd *p,nfds_t n,int timeout){
    if(step++==0){
        struct input_event tap[]={
            {.type=EV_KEY,.code=BTN_TOUCH,.value=1},
            {.type=EV_ABS,.code=ABS_MT_POSITION_X,.value=120},
            {.type=EV_ABS,.code=ABS_MT_POSITION_Y,.value=197},
            {.type=EV_SYN,.code=SYN_MT_REPORT},
            {.type=EV_SYN,.code=SYN_REPORT},
            {.type=EV_KEY,.code=BTN_TOUCH},
            {.type=EV_SYN,.code=SYN_REPORT}};
        assert(write(pipefd[1],tap,sizeof tap)==sizeof tap);
        return poll(p,n,timeout);
    }
    stop=1;
    return 0;
}
int main(void){
    for(offset=0;offset<=480;offset+=240){
        mem=tmpfile();assert(mem);
        assert(!ftruncate(fileno(mem),720*1024));
        assert(!pipe(pipefd));
        assert(!fcntl(pipefd[0],F_SETFL,O_NONBLOCK));
        step=stop=0;
        assert(!live()&&step==2);
        render(&(struct state){.page=1},0,(struct tm){0},-1,-1);
        for(int j=0;j<720;j++){
            uint32_t row[256];
            assert(pread(fileno(mem),row,sizeof row,j*1024)==sizeof row);
            for(int i=0;i<256;i++){
                int y=j-offset;
                uint32_t want=y>=0&&y<H&&i<W?(pixels[y*W+i]|0xff000000):0;
                assert(row[i]==want);
            }
        }
        close(pipefd[0]);close(pipefd[1]);fclose(mem);
        printf("SIM_LIVE_TAP_OK offset=%d\n",offset);
    }
    return 0;
}
