#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define W 240
#define H 240
#define PAGES 7
#define THEMES 3
#define WALLS 6
static uint32_t pixels[W*H];
static volatile sig_atomic_t stop;
struct state { int page,theme,wall,running,pet; long long elapsed,started; };
static const uint32_t accents[]={0x53f0cf,0x89aaff,0xffad72};
static const uint32_t backgrounds[]={0x091923,0x161a35,0x2a1328,0x0a2830,0x26251a,0x171c22};
static const char *names[]={"CLOCK","APPS","STOPWATCH","CALENDAR","SYSTEM","PET","STYLE"};
static const char *appnames[]={"TIMER","DATE","SYSTEM","PET","STYLE"};
/* 5x7 font, uppercase A-Z then digits, space and symbols. */
static const unsigned char glyph[][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14},{0,0,0,0,0,0,0},{0,4,4,0,4,4,0},{0,0,0,31,0,0,0},{17,2,4,8,17,0,0},{0,0,0,0,0,12,12},{1,2,4,4,4,8,16}};
static int gi(char c){ if(c>='A'&&c<='Z')return c-'A';if(c>='0'&&c<='9')return c-'0'+26;switch(c){case ':':return 37;case '-':return 38;case '%':return 39;case '.':return 40;case '/':return 41;default:return 36;}}
static void point(int x,int y,uint32_t c){if(x>=0&&x<W&&y>=0&&y<H)pixels[y*W+x]=c;}
static void rect(int x,int y,int w,int h,uint32_t c){for(int j=0;j<h;j++)for(int i=0;i<w;i++)point(x+i,y+j,c);}
static void disc(int x,int y,int r,uint32_t c){for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r)point(x+i,y+j,c);}
static void roundrect(int x,int y,int w,int h,uint32_t c){rect(x+8,y,w-16,h,c);rect(x,y+8,w,h-16,c);disc(x+8,y+8,8,c);disc(x+w-9,y+8,8,c);disc(x+8,y+h-9,8,c);disc(x+w-9,y+h-9,8,c);}
static void label(int x,int y,const char *s,int k,uint32_t c){for(;*s;s++,x+=6*k){const unsigned char *g=glyph[gi(*s)];for(int j=0;j<7;j++)for(int i=0;i<5;i++)if(g[j]&(1<<(4-i)))rect(x+i*k,y+j*k,k,k,c);}}
static void center(int y,const char *s,int k,uint32_t c){label((W-(int)strlen(s)*6*k+k)/2,y,s,k,c);}
static long long ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (long long)t.tv_sec*1000+t.tv_nsec/1000000;}
static long long duration(struct state *s,long long now){return s->elapsed+(s->running?now-s->started:0);}
static long readnum(const char *path){FILE *f=fopen(path,"r");long n=-1;if(f){if(fscanf(f,"%ld",&n)!=1)n=-1;fclose(f);}return n;}
static void render(struct state *s,long long now,struct tm dt,long battery,long ram){
    char t[44]; uint32_t a=accents[s->theme], b=backgrounds[s->wall], white=0xf4f9ff;
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){int dx=x-120,dy=y-120;int q=dx*dx+dy*dy;point(x,y,q>118*118?0x02050a:b);if(q>=113*113&&q<=115*115)point(x,y,a);}
    center(25,names[s->page],2,a);
    if(s->page==0){snprintf(t,sizeof t,"%02d:%02d",dt.tm_hour,dt.tm_min);center(77,t,7,white);snprintf(t,sizeof t,"%02d/%02d/%04d",dt.tm_mday,dt.tm_mon+1,dt.tm_year+1900);center(139,t,2,white);if(battery>=0&&battery<=100)snprintf(t,sizeof t,"%ld%%",battery);else strcpy(t,"BATTERY N/A");center(166,t,2,a);roundrect(75,188,90,24,0x23394b);center(193,"APPS",2,white);}
    else if(s->page==1){for(int i=0;i<5;i++){int x=i==4?73:30+(i%2)*94,y=56+(i/2)*45;roundrect(x,y,86,38,0x213246);label(x+9,y+11,appnames[i],2,i==4?a:white);}}
    else if(s->page==2){long long z=duration(s,now)/10;snprintf(t,sizeof t,"%02lld:%02lld",z/6000%100,z/100%60);center(76,t,6,white);snprintf(t,sizeof t,"%02lld",z%100);center(124,t,3,a);roundrect(35,164,83,36,0x234d48);roundrect(126,164,79,36,0x384254);label(44,175,s->running?"PAUSE":"START",2,white);label(136,175,"RESET",2,white);}
    else if(s->page==3){snprintf(t,sizeof t,"%02d",dt.tm_mday);center(67,t,10,white);snprintf(t,sizeof t,"%02d/%04d",dt.tm_mon+1,dt.tm_year+1900);center(154,t,3,a);}
    else if(s->page==4){center(65,"BATTERY",2,white);if(battery>=0&&battery<=100)snprintf(t,sizeof t,"%ld%%",battery);else strcpy(t,"N/A");center(89,t,4,a);center(137,"RAM TOTAL",2,white);if(ram>=0)snprintf(t,sizeof t,"%ld MB",ram);else strcpy(t,"N/A");center(161,t,3,white);}
    else if(s->page==5){roundrect(51,62,138,98,0x132e3c);disc(91,100,12,a);disc(149,100,12,a);rect(105,128,30,s->pet?8:3,a);center(178,s->pet?"HELLO":"TAP ME",3,white);center(201,"OFFLINE PET",1,a);}
    else {center(66,"WALLPAPER",2,white);roundrect(47,89,146,40,0x293b4b);snprintf(t,sizeof t,"%d / %d",s->wall+1,WALLS);center(101,t,3,a);center(147,"ACCENT",2,white);for(int i=0;i<THEMES;i++)disc(76+44*i,180,16,accents[i]);}
    for(int i=0;i<PAGES;i++)disc(90+10*i,222,i==s->page?3:2,i==s->page?a:0x647887);
}
static void gesture(struct state *s,int x,int y,int ex,int ey,long long now){
    int dx=ex-x,dy=ey-y;
    if(abs(dx)>35&&abs(dx)>abs(dy)){s->page=(s->page+(dx<0?1:PAGES-1))%PAGES;return;}
    if(abs(dy)>35&&abs(dy)>abs(dx)){s->page=dy<0?1:0;return;}
    if(abs(dx)>20||abs(dy)>20)return;
    if(s->page==0&&y>=180)s->page=1;
    else if(s->page==1&&y>=56&&y<184){int row=(y-56)/45,col=x>=124;int i=row==2?4:2*row+col;if(i<5)s->page=i+2;}
    else if(s->page==2&&y>=160&&y<205){if(x<120){if(s->running)s->elapsed=duration(s,now);else s->started=now;s->running=!s->running;}else{s->elapsed=0;s->started=now;}}
    else if(s->page==5)s->pet=!s->pet;
    else if(s->page==6){if(y>=89&&y<=129)s->wall=(s->wall+1)%WALLS;else if(y>=160&&y<=200){int i=(x-54)/44;if(x>=54&&i>=0&&i<THEMES)s->theme=i;}}
}
static int preview(const char *path,int page,int wall,int theme){struct state s={.page=page,.wall=wall,.theme=theme};struct tm d={.tm_hour=10,.tm_min=48,.tm_mday=1,.tm_mon=0,.tm_year=127};render(&s,0,d,-1,-1);FILE*f=fopen(path,"wb");if(!f)return 1;fprintf(f,"P6\n240 240\n255\n");for(int i=0;i<W*H;i++){unsigned char p[]={pixels[i]>>16,pixels[i]>>8,pixels[i]};if(fwrite(p,1,3,f)!=3){fclose(f);return 1;}}return fclose(f)!=0;}
static void signal_handler(int sig){(void)sig;stop=1;}
static int android_running(void){char s[256]={0};int fd=open("/proc/1/cmdline",O_RDONLY);if(fd<0)return 1;ssize_t n=read(fd,s,sizeof s-1);close(fd);if(n<=0)return 1;return access("/system/bin/surfaceflinger",F_OK)==0||access("/system/bin/getprop",F_OK)==0;}
static int touch_open(void){for(int i=0;i<64;i++){char p[64],n[128]={0};snprintf(p,sizeof p,"/dev/input/event%d",i);int fd=open(p,O_RDONLY|O_NONBLOCK);if(fd<0)continue;struct input_absinfo x,y;if(ioctl(fd,EVIOCGNAME(sizeof n),n)>=0&&strcmp(n,"mtk-tpd")==0&&ioctl(fd,EVIOCGABS(ABS_MT_POSITION_X),&x)==0&&ioctl(fd,EVIOCGABS(ABS_MT_POSITION_Y),&y)==0&&x.minimum==0&&x.maximum==240&&y.minimum==0&&y.maximum==240)return fd;close(fd);}return -1;}
static int live(void){
    if(android_running()){fputs("Refusing direct display while Android may be running\n",stderr);return 3;}
    int fd=open("/dev/graphics/fb0",O_RDWR);if(fd<0)fd=open("/dev/fb0",O_RDWR);if(fd<0){perror("framebuffer");return 4;}
    struct fb_fix_screeninfo f;struct fb_var_screeninfo v;
    if(ioctl(fd,FBIOGET_FSCREENINFO,&f)<0||ioctl(fd,FBIOGET_VSCREENINFO,&v)<0){close(fd);return 4;}
    uint64_t start=(uint64_t)v.yoffset*f.line_length+4ULL*v.xoffset,end=start+(H-1ULL)*f.line_length+W*4ULL;
    if(v.xres!=W||v.yres!=H||v.bits_per_pixel!=32||f.type!=FB_TYPE_PACKED_PIXELS||v.red.offset!=16||v.green.offset!=8||v.blue.offset!=0||v.red.length!=8||v.green.length!=8||v.blue.length!=8||v.transp.offset!=24||v.transp.length!=8||end>f.smem_len||f.smem_len>64*1024*1024||((uint64_t)v.xoffset+W)*4>f.line_length||(uint64_t)v.yoffset+H>v.yres_virtual||(uint64_t)v.xoffset+W>v.xres_virtual){close(fd);fputs("Unsupported display geometry\n",stderr);return 4;}
    int tfd=touch_open();if(tfd<0){close(fd);fputs("Touch not ready\n",stderr);return 5;}
    unsigned char *fb=mmap(0,f.smem_len,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);if(fb==MAP_FAILED){close(fd);close(tfd);return 4;}
    struct state s={0};int x=120,y=120,sx=0,sy=0,down=0,begin=0,endtouch=0;signal(SIGINT,signal_handler);signal(SIGTERM,signal_handler);
    struct pollfd p={tfd,POLLIN,0};
    long long next=0;int failed=0;
    while(!stop){
        long long now=ms();
        if(now>=next){struct fb_var_screeninfo nv;if(ioctl(fd,FBIOGET_VSCREENINFO,&nv)<0||nv.xoffset!=v.xoffset||nv.yoffset!=v.yoffset||nv.xres!=W||nv.yres!=H||nv.bits_per_pixel!=32){failed=1;break;}time_t wall=time(NULL);struct tm d;localtime_r(&wall,&d);long ram=-1;FILE*m=fopen("/proc/meminfo","r");if(m){if(fscanf(m,"MemTotal: %ld",&ram)==1)ram/=1024;else ram=-1;fclose(m);}
            render(&s,now,d,readnum("/sys/class/power_supply/battery/capacity"),ram);
            for(int j=0;j<H;j++){uint32_t row[W];for(int i=0;i<W;i++)row[i]=pixels[j*W+i]|0xff000000;memcpy(fb+start+j*f.line_length,row,sizeof row);}
            next=now+(s.page==2&&s.running?125:500);
        }
        int q=poll(&p,1,100);if(q<0){if(errno==EINTR)continue;failed=1;break;}if(p.revents&(POLLERR|POLLHUP|POLLNVAL)){failed=1;break;}
        if(q>0){struct input_event e;ssize_t n;while((n=read(tfd,&e,sizeof e))==(ssize_t)sizeof e){if(e.type==EV_ABS&&(e.code==ABS_MT_POSITION_X||e.code==ABS_X))x=e.value;if(e.type==EV_ABS&&(e.code==ABS_MT_POSITION_Y||e.code==ABS_Y))y=e.value;if(e.type==EV_KEY&&e.code==BTN_TOUCH){if(e.value==1)begin=1;else if(e.value==0)endtouch=1;}if(e.type==EV_SYN&&e.code==SYN_REPORT){if(begin){sx=x;sy=y;down=1;begin=0;}if(endtouch){if(down)gesture(&s,sx,sy,x,y,ms());down=0;endtouch=0;next=0;}}}if(n==0||(n<0&&errno!=EAGAIN&&errno!=EINTR)){failed=1;break;}}
    }
    munmap(fb,f.smem_len);close(tfd);close(fd);return failed?6:0;
}
static int test(void){struct state s={0};gesture(&s,120,197,120,197,0);if(s.page!=1)return 1;gesture(&s,70,75,70,75,0);if(s.page!=2)return 2;gesture(&s,60,175,60,175,1000);if(duration(&s,2500)!=1500)return 3;gesture(&s,60,175,60,175,2500);if(duration(&s,5000)!=1500)return 4;gesture(&s,150,180,150,180,6000);if(duration(&s,6500)!=0)return 5;s.page=6;gesture(&s,120,100,120,100,0);if(s.wall!=1)return 6;gesture(&s,164,180,164,180,0);if(s.theme!=2)return 7;gesture(&s,200,100,70,100,0);if(s.page!=0)return 8;puts("8 interaction checks passed");return 0;}
int main(int argc,char**argv){if(argc==2&&!strcmp(argv[1],"test"))return test();if(argc==2&&!strcmp(argv[1],"standalone"))return live();if(argc==6&&!strcmp(argv[1],"preview")){int p=atoi(argv[3]),w=atoi(argv[4]),t=atoi(argv[5]);if(p<0||p>=PAGES||w<0||w>=WALLS||t<0||t>=THEMES)return 2;return preview(argv[2],p,w,t);}fprintf(stderr,"nexus test | preview FILE PAGE WALL THEME | standalone\n");return 2;}
