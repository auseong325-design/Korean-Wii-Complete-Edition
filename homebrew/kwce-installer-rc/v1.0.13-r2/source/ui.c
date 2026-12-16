/* 640 x 480 logical canvas. Only a menu change repaints the whole screen.
 * The IR pointer restores/redraws a small rectangle of the displayed XFB. */
#include "ui.h"
#include <stdio.h>
#include <string.h>
#include <ogc/lwp_watchdog.h>

__asm__(".section .rodata\n.balign 4\n.global kwce_ui_art\nkwce_ui_art:\n"
        ".incbin \"ui-art.bin\"\n.previous");
extern const u8 kwce_ui_art[];

#define W 640
#define H 480
#define INK 0x172c39
#define MUTED 0x354956
#define BLUE 0x005472
#define WHITE 0xffffff
static u16 canvas[H][W];
static u32 yuv[65536];
static u32 *xfb[2];
static GXRModeObj *video;
static int front, stride, pointer_x = -64, pointer_y = -64;
static const char *release;
static struct { int x,y,w,h,key; } hits[18];
static unsigned nhits;

static u16 rgb(int r, int g, int b) { return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3); }
static u16 colour(int c) { return rgb(c >> 16, (c >> 8) & 255, c & 255); }
static int mix(int a, int b, int t) { return (a * (255 - t) + b * t) / 255; }
static u16 gradient(int a, int b, int t)
{
    return rgb(mix(a >> 16, b >> 16, t), mix(a >> 8 & 255, b >> 8 & 255, t), mix(a & 255, b & 255, t));
}

int ui_init(GXRModeObj *mode, const char *version)
{
    video = mode; release = version;
    stride = (mode->fbWidth + 15) & ~15;
    for (int i = 0; i < 2; i++) {
        xfb[i] = SYS_AllocateFramebuffer(mode);
        if (!xfb[i]) return 0;
    }
    for (int i = 0; i < 65536; i++) {
        int r = (i >> 11) * 255 / 31, g = ((i >> 5) & 63) * 255 / 63, b = (i & 31) * 255 / 31;
        int y = 16 + ((66*r + 129*g + 25*b + 128) >> 8);
        int u = 128 + ((-38*r - 74*g + 112*b + 128) >> 8);
        int v = 128 + ((112*r - 94*g - 18*b + 128) >> 8);
        yuv[i] = (y << 16) | (u << 8) | v;
    }
    return 1;
}

static int cursor_colour(int x, int y)
{
    /* Pointing finger with a dark outline, kept inside the 16 x 21 IR update. */
    static const char hand[][16] = {
        "   ##", "  #ww#", "  #ww#", "  #ww#", "  #ww#",
        "  #ww###", "  #ww#ww###", "  #ww#ww#ww##", "  #wwwwwwww#w#",
        "###wwwwwwwwww#", "#ww#wwwwwwwww#", "#www#wwwwwwww#",
        " #wwwwwwwwwww#", "  #wwwwwwwwww#", "   #wwwwwwww#",
        "    #wwwwwww#", "     #wwwww#", "     #######"
    };
    x -= pointer_x; y -= pointer_y;
    if (x < 0 || x >= 16 || y < 0 || y >= (int)(sizeof hand/sizeof hand[0])) return -1;
    char pixel = hand[y][x];
    return pixel=='#' ? colour(0x234555) : pixel=='w' ? 65535 : -1;
}

static void transfer(int x, int y, int w, int h, int pointer)
{
    int x0 = x > 0 ? (x * video->fbWidth / W) & ~1 : 0;
    int y0 = y > 0 ? y * video->xfbHeight / H : 0;
    int x1 = x+w >= W ? video->fbWidth : ((x+w)*video->fbWidth/W + 3) & ~1;
    int y1 = y+h >= H ? video->xfbHeight : (y+h)*video->xfbHeight/H + 1;
    if (x1 > video->fbWidth) x1 = video->fbWidth;
    if (x0 >= x1 || y0 >= y1) return;
    for (int j = y0; j < y1; j++) {
        int sy = j * H / video->xfbHeight;
        u32 *row = xfb[front] + j * stride / 2;
        for (int i = x0; i < x1; i += 2) {
            int sx = i * W / video->fbWidth, nx = (i+1)*W/video->fbWidth;
            int a = pointer ? cursor_colour(sx,sy) : -1, b = pointer ? cursor_colour(nx,sy) : -1;
            u32 p = yuv[a < 0 ? canvas[sy][sx] : a], q = yuv[b < 0 ? canvas[sy][nx] : b];
            row[i/2] = ((p & 0xff0000) << 8) | ((((p>>8 & 255) + (q>>8 & 255)) / 2) << 16)
                       | ((q >> 8) & 0xff00) | (((p & 255) + (q & 255)) / 2);
        }
        if (pointer) DCFlushRange(row + x0/2, (x1-x0)*2);
    }
}

void ui_show(void)
{
    front ^= 1;
    pointer_x = pointer_y = -64;
    transfer(0,0,W,H,0);
    DCFlushRange(xfb[front], stride * video->xfbHeight * 2);
    VIDEO_SetNextFramebuffer(xfb[front]); VIDEO_Flush(); VIDEO_WaitVSync();
}

int ui_pointer(int x, int y)
{
    if (x < 0 || x >= W || y < 0 || y >= H) x = y = -64;
    if (x != pointer_x || y != pointer_y) {
        int ox = pointer_x, oy = pointer_y;
        pointer_x = x; pointer_y = y;
        if (ox >= 0) transfer(ox,oy,16,21,1);
        if (x >= 0) transfer(x,y,16,21,1);
    }
    for (unsigned i = 0; i < nhits; i++)
        if (x >= hits[i].x && x < hits[i].x + hits[i].w && y >= hits[i].y && y < hits[i].y + hits[i].h)
            return hits[i].key;
    return K_NONE;
}

static void hit(int x, int y, int w, int h, int key)
{
    if (key && nhits < sizeof hits / sizeof hits[0])
        hits[nhits++] = (typeof(hits[0])){x,y,w,h,key};
}

/* All callers use rectangles inside the logical TV canvas. */
static void box(int x, int y, int w, int h, int radius, int top, int bottom)
{
    for (int j = 0; j < h; j++) {
        int edge = j < radius ? radius-1-j : j >= h-radius ? j-(h-radius) : 0;
        int inset = 0;
        while ((radius-inset)*(radius-inset) + edge*edge > radius*radius) inset++;
        u16 c = gradient(top, bottom, 255*j/(h > 1 ? h-1 : 1));
        for (int i = inset; i < w-inset; i++) canvas[y+j][x+i] = c;
    }
}

static void blend(int x, int y, u16 ink, int alpha)
{
    if (!alpha || x < 0 || x >= W || y < 0 || y >= H) return;
    u16 bg = canvas[y][x];
    int r = ((ink>>11)*alpha + (bg>>11)*(15-alpha))/15;
    int g = (((ink>>5)&63)*alpha + ((bg>>5)&63)*(15-alpha))/15;
    int b = ((ink&31)*alpha + (bg&31)*(15-alpha))/15;
    canvas[y][x] = (r<<11) | (g<<5) | b;
}

/* The lower lip and the dark socket stay visible under a latched key. */
static void keycap(int x, int y, int w, int h, int r, int selected)
{
    box(x,y+1,w,h,r,0x45545e,0xf2f5f4);
    box(x+1,y,w-2,h-1,r-1,0x53616a,0x3c4850);
    box(x+2,y+1,w-4,h-4,r-2,selected ? 0x29b7df : WHITE,
                                  selected ? 0x0076a2 : 0x7c8a93);
    box(x+4,y+3,w-8,h-9,r-4,selected ? 0xddfaff : 0xf1f3f2,
                                   selected ? 0x9fcbd6 : 0xc0c9cd);
}

static void lamp(int x, int y, int active)
{
    box(x,y,14,5,2,0x49585f,0xf3f4ef);
    box(x+2,y+1,10,2,1,active ? 0x52dfff : 0x596970,active ? 0x008fcb : 0x77848b);
}

static unsigned count(void) { return kwce_ui_art[0]*256u + kwce_ui_art[1]; }
static unsigned next_char(const char **s)
{
    const u8 *p = (const u8 *)*s; unsigned c = *p++;
    if (c >= 0xc2 && c <= 0xdf && (*p & 0xc0) == 0x80) c = ((c&31)<<6) | (*p++&63);
    else if (c >= 0xe0 && c <= 0xef && (p[0]&0xc0)==0x80 && (p[1]&0xc0)==0x80) {
        c = ((c&15)<<12) | ((p[0]&63)<<6) | (p[1]&63); p += 2;
    }
    *s = (const char *)p;
    return c;
}

static const u8 *glyph(unsigned code, int big)
{
    int n = count(), lo = 0, hi = n;
    const u8 *codes = kwce_ui_art + 2;
    while (lo < hi) {
        int mid = (lo+hi)/2;
        unsigned v = codes[2*mid]*256u + codes[2*mid+1];
        if (v < code) lo=mid+1; else hi=mid;
    }
    if (lo == n || codes[2*lo]*256u+codes[2*lo+1] != code) lo='?'-32;
    return codes + 2*n + (big ? n*181 + lo*337 : lo*181);
}

static void label(int x, int y, int limit, const char *s, int big, int c)
{
    int width = big ? 24 : 18, height = big ? 28 : 20;
    while (*s) {
        const u8 *g = glyph(next_char(&s),big);
        if (x + *g > limit) break;
        for (int j=0; j<height; j++)
            for (int i=0; i<width; i++) {
                u8 pair = g[1+(j*width+i)/2];
                blend(x+i,y+j,colour(c),i&1 ? pair&15 : pair>>4);
            }
        x += *g;
    }
}

void ui_begin(const char *title, const char *right)
{
    nhits = 0;
    for (int y=0; y<H; y++) {
        u16 c = gradient(y%4 ? 0xc7cdd0 : 0xc1c8cb, y%4 ? 0xaab4bb : 0xa5afb6, y*255/H);
        for (int x=0; x<W; x++) canvas[y][x]=c;
    }
    box(0,0,W,54,0,0xf1f2ef,0xb8c1c5);
    box(0,53,W,4,0,0x737e85,0xf1f2ee);
    box(230,31,58,5,2,0x435058,0xe7ebeb);
    box(234,32,50,2,1,0x26b8e9,0x007dae);
    label(28,18,114,"KWCE",1,BLUE); label(106,22,480,"Wii 설치 도우미",0,MUTED);
    label(542,22,620,release,0,MUTED);
    label(29,71,400,title,1,INK); label(403,76,617,right,0,MUTED);
    /* Shallow concave edge of the Wii Menu's lower control panel. */
    box(0,416,W,64,0,0xe4e7e6,0x949fa7);
    for (int x=0;x<W;x++) {
        int dx=x-W/2, edge=416-dx*dx/9000;
        for (int y=edge;y<418;y++) {
            int d=y-edge;
            canvas[y][x]=colour(d==0 ? 0x587580 : d==1 ? 0x55c5e2 :
                                d==2 ? 0xf4f6f1 : 0xe4e7e6);
        }
    }
}

void ui_caption(int y, const char *s) { label(32,y,611,s,0,MUTED); }
void ui_pages(int page, int total)
{
    if (total<=1) return;
    char n[32];
    snprintf(n,sizeof n,"%d / %d",page+1,total);
    keycap(423,65,42,34,14,0); label(437,72,465,"◀",0,BLUE);
    label(482,72,552,n,0,MUTED);
    keycap(565,65,42,34,14,0); label(579,72,607,"▶",0,BLUE);
    hit(423,65,42,34,K_PREV); hit(565,65,42,34,K_NEXT);
}
void ui_tile(int x, int y, int icon, const char *name, const char *status, int selected, int key)
{
    static const int colours[] = {0xf1ad39,0x548bc7,0x59a19b,0xdf8a81,0x80ab69,0xb26d68,0x7c9eaf,
                                  0x5488ba,0xc480aa,0x8fa666,0xd39258,0x71a0ac,0x868bb8,0x699c9b};
    keycap(x,y,282,77,16,selected);
    if (icon < 0 || icon >= 14) icon=5;
    box(x+13,y+15,46,47,12,0x516069,0xf6f7f4);
    int tint = colours[icon];
    box(x+15,y+17,42,42,10,tint,((tint & 0xfefefe)>>1));
    box(x+22,y+18,27,2,1,0xecf6f5,tint);
    lamp(x+248,y+15,selected);
    const u8 *mask = kwce_ui_art+2+count()*(2+181+337)+icon*28*28;
    for (int j=0;j<28;j++) for (int i=0;i<28;i++) blend(x+22+i,y+24+j,65535,mask[j*28+i]>>4);
    label(x+69,y+12,x+247,name,1,INK);
    label(x+70,y+44,x+276,status,0,selected ? BLUE : MUTED);
    hit(x,y,282,77,key);
}

void ui_option(int y, const char *s, const char *shortcut, int selected, int key)
{
    keycap(31,y,578,46,15,selected);
    label(52,y+8,505,s,1,INK); label(506,y+13,599,shortcut,0,BLUE); hit(31,y,578,46,key);
}

void ui_button(int x, int width, const char *s, int key)
{
    keycap(x,423,width,36,16,0);
    /* The leading shortcut is the legend moulded into a remote key. */
    const char *gap=strchr(s,' ');
    if (gap && gap>s && gap-s<6) {
        char legend[6]={0};
        memcpy(legend,s,gap-s);
        while (*gap==' ') gap++;
        int key_w=0, text_w=0;
        for (const char *p=legend; *p;) key_w+=*glyph(next_char(&p),0);
        for (const char *p=gap; *p;) text_w+=*glyph(next_char(&p),0);
        key_w+=12;
        int left=x+(width-key_w-text_w-5)/2;
        box(left,429,key_w,22,10,0x546771,0xf8faf6);
        box(left+1,430,key_w-2,19,9,0xf5f7f5,0xb2c2c8);
        label(left+6,429,left+key_w,legend,0,BLUE);
        label(left+key_w+5,430,x+width,gap,0,INK);
    } else label(x+10,430,x+width,s,0,INK);
    hit(x,423,width,36,key);
}

#define LOG_ROWS 144
#define VIEW_ROWS 13
static char lines[LOG_ROWS][160], heading[80] = "작업 기록";
static int first, used, offset;
static u64 last_paint;

void ui_log_reset(const char *title)
{
    first=used=offset=0; last_paint=0;
    snprintf(heading,sizeof heading,"%s",title);
}

static void add_line(const char *s, size_t len)
{
    if (used==LOG_ROWS) { first=(first+1)%LOG_ROWS; used--; }
    char *dst=lines[(first+used++)%LOG_ROWS];
    memcpy(dst,s,len); dst[len]=0;
}

void ui_log_append(const char *text)
{
    /* Keep whole words where possible; hard-wrap paths before the TV margin. */
    while (*text) {
        const char *p=text, *space=NULL;
        int width=0;
        while (*p && *p!='\n') {
            const char *next=p;
            int advance=*glyph(next_char(&next),0);
            if (next-text>=159 || width+advance>540) break;
            width+=advance; if (*p==' ' && width>30) space=p; p=next;
        }
        if (*p && *p!='\n' && space) p=space;
        add_line(text,p-text);
        text=(*p=='\n' || *p==' ') ? p+1 : p;
    }
    offset=0;
    u64 now=gettime();
    if (!last_paint || ticks_to_millisecs(now-last_paint)>200) {
        ui_log_show("",0,"",0); last_paint=now;
    }
}

void ui_log_show(const char *left, int leftkey, const char *right, int rightkey)
{
    ui_begin(heading,used>VIEW_ROWS ? "위 / 아래   기록 보기" : "");
    box(30,108,580,286,16,0x5e6a71,0xf5f6f1);
    box(32,110,576,281,14,0xcbd5d6,0xe3e9e7);
    int start=used-VIEW_ROWS-offset; if (start<0) start=0;
    for (int i=0;i<VIEW_ROWS && i+start<used;i++)
        label(46,120+i*20,598,lines[(first+start+i)%LOG_ROWS],0,INK);
    if (*left) ui_button(31,275,left,leftkey);
    if (*right) ui_button(334,275,right,rightkey);
    ui_show();
}

int ui_scroll(int delta)
{
    int next=offset+delta;
    if (next<0 || next>used-VIEW_ROWS) return 0;
    offset=next; return 1;
}
