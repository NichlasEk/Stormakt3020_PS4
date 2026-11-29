#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "runtime.h"
#include "wasi.h"
#ifdef STORMAKT_PS4
#include <orbis/Pad.h>
#include <orbis/libkernel.h>
#include <orbis/UserService.h>
#define APP "/app0"
#define SAVES "/data/stormakt3020"
static int pad = -1;
#else
#define APP "."
#define SAVES "./saves"
#endif

enum { W = 400, H = 280, frameBytes = W * H * 4 };
static unsigned char pixels[frameBytes], input[24], event[5];
static size_t consumed, eventBytes, inputOffset = sizeof(input);
#ifdef STORMAKT_PS4
int videoInit(void);
void videoPresent(const uint32_t *pixels);
#else
static SDL_Window *window;
static SDL_Surface *source, *screen;
static Uint64 nextTick;
#endif
static int cursorX = W/2, cursorY = H/2;
static unsigned frames;
static void checkpoint(const char *message) {
    fprintf(stderr, "Stormakt: %s\n", message);
#ifdef STORMAKT_PS4
    FILE *log=fopen(SAVES "/startup.log","a");
    if (log) { fprintf(log,"%s\n",message); fclose(log); }
#endif
}
void soundInit(void);
void soundEvent(unsigned kind, int value);

void trap(Trap code) { fprintf(stderr, "Stormakt runtime: %s\n", trapDescription(code)); abort(); }
wasmMemory *wasiMemory(wasmModuleInstance *instance) {
    return m6_dotnetExport6_memory((m6_dotnetInstance*)instance);
}

static void present(void) {
#ifdef STORMAKT_PS4
    videoPresent((const uint32_t*)pixels);
#else
    SDL_Rect dst = {0, 0, screen->h * W / H, screen->h};
    if (dst.w > screen->w) { dst.w = screen->w; dst.h = dst.w * H / W; }
    dst.x = (screen->w-dst.w)/2;
    dst.y = (screen->h-dst.h)/2;
    SDL_BlitScaled(source, NULL, screen, &dst);
    SDL_UpdateWindowSurface(window);

#ifndef STORMAKT_PS4
    if (getenv("STORMAKT_SMOKE") && frames == 10) {
        if (SDL_SaveBMP(source, "smoke.bmp") != 0) exit(1);
        exit(0);
    }
#endif
    Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 now = SDL_GetPerformanceCounter();
    nextTick += freq / 60;
    if (nextTick > now) SDL_Delay((Uint32)((nextTick-now)*1000/freq));
    else if (now-nextTick > freq/15) nextTick = now;
#endif
    ++frames;
#ifdef STORMAKT_PS4
    static uint64_t intervalStart;
    if (frames % 120 == 1) intervalStart = sceKernelGetProcessTime();
    if (frames % 120 == 0 && frames <= 1200) {
        uint64_t elapsed = sceKernelGetProcessTime() - intervalStart;
        char message[96];
        snprintf(message, sizeof(message), "Frame %u: 119 game ticks in %llu us", frames,
                 (unsigned long long)elapsed);
        checkpoint(message);
    }
#endif
    if (frames==1 || frames==120) checkpoint(frames==1 ? "First game frame" : "120 game frames");
}

static void receive(const unsigned char *data, size_t size) {
    while (size > 0) {
        if (consumed < frameBytes) {
            size_t n = frameBytes-consumed;
            if (n > size) n = size;
            memcpy(pixels+consumed,data,n);
            consumed += n; data += n; size -= n;
        } else if (!eventBytes && !*data) {
            ++data; --size; consumed = 0;
            present();
        } else {
            event[eventBytes++] = *data++; --size;
            if (eventBytes == sizeof(event)) {
                int value; memcpy(&value,event+1,4);
                soundEvent(event[0],value); eventBytes=0;
            }
        }
    }
}

static int axis(int raw) { return (raw-128)*256; }
static int clamp(int n,int max) { return n<0 ? 0 : n>max ? max : n; }

static void pollPad(void) {
    uint32_t buttons=0, mouse=0;
    int16_t x=0,y=0;
    int pointing=0, pointerMode=0, dx=0, dy=0;
    #ifndef STORMAKT_PS4
    SDL_Event evt;
    while (SDL_PollEvent(&evt)) if (evt.type==SDL_QUIT) exit(0);
    #endif
#ifdef STORMAKT_PS4
    OrbisPadData state={0};
    if (pad >= 0 && scePadReadState(pad,&state)>=0 && state.connected) {
        static const unsigned keys[] = {ORBIS_PAD_BUTTON_UP, ORBIS_PAD_BUTTON_DOWN,
            ORBIS_PAD_BUTTON_LEFT, ORBIS_PAD_BUTTON_RIGHT, ORBIS_PAD_BUTTON_OPTIONS,
            ORBIS_PAD_BUTTON_CROSS, ORBIS_PAD_BUTTON_CIRCLE, ORBIS_PAD_BUTTON_SQUARE,
            ORBIS_PAD_BUTTON_TRIANGLE, ORBIS_PAD_BUTTON_L1};
        for (unsigned i=0;i<sizeof(keys)/sizeof(keys[0]);++i)
            if (state.buttons & keys[i]) buttons |= 2u<<i;
        x=axis(state.leftStick.x); y=axis(state.leftStick.y);
        if (x < -12000) buttons|=8;
        if (x > 12000) buttons|=16;
        if (y < -12000) buttons|=2;
        if (y > 12000) buttons|=4;
        dx=axis(state.rightStick.x)/6000; dy=axis(state.rightStick.y)/6000;
        cursorX=clamp(cursorX+dx,W-1); cursorY=clamp(cursorY+dy,H-1);
        if (state.touch.fingers) {
            cursorX=clamp(state.touch.touch[0].x*W/1920,W-1);
            cursorY=clamp(state.touch.touch[0].y*H/942,H-1);
        }
        mouse=((state.buttons & (ORBIS_PAD_BUTTON_R2|ORBIS_PAD_BUTTON_TOUCH_PAD))?1:0)
              | ((state.buttons & ORBIS_PAD_BUTTON_L2)?2:0);
        pointing=1; pointerMode=state.touch.fingers ? 3 : 1;
    }
#else
    if (frames==3 || frames==7) buttons=32;
#endif
    memset(input,0,sizeof(input));
    memcpy(input,&buttons,4); memcpy(input+4,&x,2); memcpy(input+6,&y,2);
    memcpy(input+8,&cursorX,4); memcpy(input+12,&cursorY,4);
    memcpy(input+16,&mouse,4); input[20]=pointing;
    input[21]=pointerMode; input[22]=(uint8_t)dx; input[23]=(uint8_t)dy;
}

#define FDREAD i22_wasiX5FsnapshotX5Fpreview17_fdX5Fread
#define FDWRITE i22_wasiX5FsnapshotX5Fpreview18_fdX5Fwrite
#define WRAP2(prefix,name) prefix##name
#define WRAP(prefix,name) WRAP2(prefix,name)
#define ARGS wasmModuleInstance *instance,U32 fd,U32 vec,U32 count,U32 result
U32 WRAP(__real_,FDREAD)(ARGS);
U32 WRAP(__real_,FDWRITE)(ARGS);
U32 WRAP(__wrap_,FDREAD)(ARGS) {
    if (fd) return WRAP(__real_,FDREAD)(instance,fd,vec,count,result);
    wasmMemory *mem=wasiMemory(instance);
    if (inputOffset==sizeof(input)) { pollPad(); inputOffset=0; }
    U32 total=0;
    for (U32 i=0;i<count && inputOffset<sizeof(input);++i) {
        U32 dst=i32_load(mem,vec+i*8), n=i32_load(mem,vec+i*8+4);
        if (n>sizeof(input)-inputOffset) n=sizeof(input)-inputOffset;
        memcpy(mem->data+dst,input+inputOffset,n); total+=n; inputOffset+=n;
    }
    i32_store(mem,result,total); return 0;
}
// The managed renderer passes pinned WASM offsets for a synchronous sprite draw.
static int drawSpriteCommand(wasmMemory *mem, U32 vec, U32 count) {
    if (count != 1 || (uint64_t)vec + 8 > mem->size) return 0;
    U32 offset = i32_load(mem, vec);
    if (i32_load(mem, vec + 4) != 52 || (uint64_t)offset + 52 > mem->size) return 0;
    int32_t cmd[13];
    memcpy(cmd, mem->data + offset, sizeof(cmd));
    if (cmd[0] != 0x53424C54) return 0;
    int sw=cmd[5], sh=cmd[6], x=cmd[7], y=cmd[8], w=cmd[9], h=cmd[10];
    U32 dest=(U32)cmd[1], source=(U32)cmd[2];
    if (cmd[3]!=W || cmd[4]!=H || sw<=0 || sh<=0 || w<=0 || h<=0 ||
        ((dest|source)&3) || (uint64_t)dest+frameBytes > mem->size ||
        (uint64_t)source+(uint64_t)sw*sh*4 > mem->size) return 0;
    int flipped=cmd[11], stride=cmd[12];
    if (stride < -1 || stride > 1) return 0;
    int margin=stride!=0;
    if ((int64_t)x+w+margin<=0 || (int64_t)y+h<=0 || x>=W+margin || y>=H) return 1;
    int left=x < -margin ? -margin : x, top=y<0?0:y;
    int right=(int64_t)x+w<W+margin?x+w:W+margin, bottom=(int64_t)y+h<H?y+h:H;
    uint32_t *frame=(uint32_t*)(mem->data+dest);
    const uint32_t *sprite=(const uint32_t*)(mem->data+source);
    for (int py=top; py<bottom; py++) {
        size_t sy=h==sh ? py-y : (uint64_t)(py-y)*sh/h;
        const uint32_t *row=sprite+sy*sw;
        for (int px=left; px<right; px++) {
            size_t sx=w==sw ? px-x : (uint64_t)(px-x)*sw/w;
            int outX=px;
            if (stride && sy>=sh*2u/3u) outX += sx<sw/2u ? stride : -stride;
            if ((unsigned)outX>=W) continue;
            uint32_t src=row[flipped ? sw-1-sx : sx], alpha=src>>24;
            if (!alpha) continue;
            uint32_t *pixel=frame+py*W+outX;
            if (alpha==255 || (!stride && !flipped && alpha>=250)) { *pixel=src; continue; }
            uint32_t dst=*pixel, inv=255-alpha;
            uint32_t r=(((src>>16)&255)*alpha+((dst>>16)&255)*inv)/255;
            uint32_t g=(((src>>8)&255)*alpha+((dst>>8)&255)*inv)/255;
            uint32_t b=((src&255)*alpha+(dst&255)*inv)/255;
            *pixel=0xff000000u|(r<<16)|(g<<8)|b;
        }
    }
    static int reported;
    if (!reported) { checkpoint("Native sprite drawing active"); reported=1; }
    return 1;
}
U32 WRAP(__wrap_,FDWRITE)(ARGS) {
    if (fd==2 && drawSpriteCommand(wasiMemory(instance),vec,count)) {
        i32_store(wasiMemory(instance),result,52);
        return 0;
    }
    if (fd!=1) return WRAP(__real_,FDWRITE)(instance,fd,vec,count,result);
    wasmMemory *mem=wasiMemory(instance); U32 total=0;
    for (U32 i=0;i<count;++i) {
        U32 p=i32_load(mem,vec+i*8), n=i32_load(mem,vec+i*8+4);
        receive(mem->data+p,n); total+=n;
    }
    i32_store(mem,result,total); return 0;
}
int main(void) {
    static m6_dotnetInstance instance;
    char *args[]={"dotnet","Stormakt",NULL};
    char *env[]={"DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1","XDG_STATE_HOME=/saves","STORMAKT_NATIVE_SPRITES=1",NULL};
    mkdir(SAVES,0777);
    checkpoint("Stormakt 0.07 starting display");
    #ifdef STORMAKT_PS4
    if (!videoInit()) return 2;
    #else
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)!=0) return 1;
    window=SDL_CreateWindow("Stormakt 3020",0,0,1280,720,0);
    if (!window || !(screen=SDL_GetWindowSurface(window))) return 2;
    source=SDL_CreateRGBSurfaceFrom(pixels,W,H,32,W*4,0xff0000,0xff00,0xff,0);
    if (!source) return 3;
    #endif
    checkpoint("Display open");
    soundInit();
#ifdef STORMAKT_PS4
    int user;
    sceUserServiceInitialize(NULL);
    if (sceUserServiceGetInitialUser(&user)>=0) {
        scePadInit(); pad=scePadOpen(user,0,0,NULL);
    }
#endif
    mkdir(SAVES,0777);
    if (!wasiInit(2,args,env) || !wasiPreopenDirectory(APP,".",NULL)
        || !wasiPreopenDirectory(SAVES,"/saves",NULL)) return 4;
    checkpoint("Starting game runtime");
    m6_dotnetInstantiate(&instance,NULL);
    #ifndef STORMAKT_PS4
    nextTick=SDL_GetPerformanceCounter();
    #endif
    m6_dotnetExport6_X5Fstart(&instance);
    return 0;
}
