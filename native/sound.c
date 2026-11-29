#include <SDL2/SDL.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#ifdef STORMAKT_PS4
#include <orbis/AudioOut.h>
#include <orbis/libkernel.h>
#include <orbis/UserService.h>
#define PREFIX "/app0/"
#else
#define PREFIX ""
#endif
typedef struct { const char *path; float gain; } Clip;
#include "clips.h"
typedef struct { Uint8 *pcm; Uint32 size, offset; float gain; } Voice;
static Voice music, radio, effects[12];
// Cached sample data stays immutable. Each mixer voice has its own playback offset.
static Voice effectClips[sizeof(StormaktSoundClips) / sizeof(Clip)];
static SDL_AudioDeviceID device;
#ifdef STORMAKT_PS4
enum { AudioFrames = 1024 };
static OrbisPthreadMutex mixerMutex;
static OrbisPthread outputThread;
static void lockMixer(void) { scePthreadMutexLock(&mixerMutex); }
static void unlockMixer(void) { scePthreadMutexUnlock(&mixerMutex); }
#else
static void lockMixer(void) { SDL_LockAudioDevice(device); }
static void unlockMixer(void) { SDL_UnlockAudioDevice(device); }
#endif
static unsigned nextEffect, duckBytes;
static int activeTrack=-1, paused;
static const char *songs[]={
    "music/tre-kronors-jarnmarsch-loop-v1", "stormakt-over-oresund-v1",
    "music/skanska-skuggor-loop-v1","music/oresund-i-brand-v1","music/silverkroppen-faltmarsch-loop-v1",
    "music/lemminkainen-gruva1-v1","music/kronans-sista-salva-loop-v2","music/rigsregnskabet-boss-loop-v1",
    "music/lemminkainen-flykt-v1","music/lemminkainen-lattnad-v1","music/snapphanens-jakt-loop-v1",
    "music/rode-hunde-drev-loop-v1","music/snapphanens-ed-seger-loop-v1","music/codex-argentum-clock-loop-v1",
    "music/kopenhamns-ring-loop-v1","music/frederik-null-loop-v1","music/oresunds-oje-loop-v1",
    "music/kungliga-armadan-loop-v1","music/christians-superfregatt-loop-v1","music/kopenhamn-landning-loop-v1",
    "music/holmen-under-staden-loop-v1","music/argentum-legender-loop-v1","music/konung-christians-vrede-loop-v1",
    "music/kopenhamn-silvergryning-loop-v1"
};
static void mix(Voice *v, Uint8 *dst, unsigned size, int loop, float gain) {
    while (v->pcm && v->offset<v->size && size) {
        unsigned n=v->size-v->offset;
        if (n>size) n=size;
        int16_t *out=(int16_t*)dst, *in=(int16_t*)(v->pcm+v->offset);
        for (unsigned i=0;i<n/2;i++) {
            int vout=out[i]+(int)(in[i]*v->gain*gain);
            out[i]=vout>32767 ? 32767 : vout < -32768 ? -32768 : vout;
        }
        dst+=n; size-=n; v->offset+=n;
        if (loop && v->offset==v->size) v->offset=0;
    }
}
static void render(void *ctx, Uint8 *out, int n) {
    (void)ctx;
    memset(out,0,n);
    if (paused) return;
    float gain=radio.offset<radio.size ? 0.34f : duckBytes ? 0.22f : 0.68f;
    mix(&music,out,n,1,gain);
    mix(&radio,out,n,0,1);
    for (int i=0;i<12;++i) mix(effects+i,out,n,0,1);
    duckBytes=duckBytes>(unsigned)n ? duckBytes-n : 0;
}
static void play(Voice *v,const char *path,float gain) {
    #ifndef STORMAKT_PS4
    SDL_AudioSpec spec;
    Voice loaded={0};
    if (!SDL_LoadWAV(path,&spec,&loaded.pcm,&loaded.size)) return;
    if (spec.freq!=48000 || spec.channels!=2 || spec.format!=AUDIO_S16LSB) {
        SDL_FreeWAV(loaded.pcm); return;
    }
    loaded.gain=gain;
    SDL_LockAudioDevice(device);
    Uint8 *old=v->pcm; *v=loaded;
    SDL_UnlockAudioDevice(device);
    SDL_FreeWAV(old);
    #else
    FILE *f=fopen(path,"rb");
    if (!f) return;
    char id[4]; uint32_t size;
    if (fseek(f,12,SEEK_SET)==0) while (fread(id,4,1,f)==1 && fread(&size,4,1,f)==1) {
        if (!memcmp(id,"data",4) && size && size<=64u*1024*1024 && size%4==0) {
            Uint8 *pcm=malloc(size);
            if (pcm && fread(pcm,1,size,f)==size) {
                lockMixer();
                Uint8 *old = v->pcm;
                *v = (Voice){pcm,size,0,gain};
                unlockMixer();
                free(old);
            } else free(pcm);
            break;
        }
        if (fseek(f,size+(size&1u),SEEK_CUR)!=0) break;
    }
    fclose(f);
    #endif
}
void soundEvent(unsigned kind,int value) {
    if (!device || value<0) return;
    char path[256];
    const Clip *clip=NULL;
    if (kind==1 && (unsigned)value<sizeof(StormaktSoundClips)/sizeof(Clip)) clip=StormaktSoundClips+value;
    if (kind==2 && (unsigned)value<sizeof(StormaktVoiceClips)/sizeof(Clip)) clip=StormaktVoiceClips+value;
    if (clip) {
        snprintf(path,sizeof(path),PREFIX "%s",clip->path);
        if (kind == 1) {
            Voice *sample = &effectClips[value];
            if (!sample->pcm) play(sample, path, clip->gain);
            if (sample->pcm) {
                lockMixer();
                effects[nextEffect++ % 12] = *sample;
                unlockMixer();
            }
        } else play(&radio, path, clip->gain);
    } else if (kind==3 && value!=activeTrack && (unsigned)value<sizeof(songs)/sizeof(songs[0])) {
        snprintf(path,sizeof(path),PREFIX "assets/stormakt3020/%s.wav",songs[value]);
        play(&music,path,1); activeTrack=value;
    } else if (kind==4 || kind==5) {
        lockMixer();
        if (kind==4) duckBytes=value*192u;
        else paused=value;
        unlockMixer();
    }
}
#ifdef STORMAKT_PS4
static void *outputLoop(void *unused) {
    (void)unused;
    static int16_t blocks[2][AudioFrames * 2];
    unsigned index = 0;
    for (;;) {
        lockMixer();
        render(NULL, (Uint8 *)blocks[index], sizeof(blocks[index]));
        unlockMixer();
        int result = sceAudioOutOutput(device - 1, blocks[index]);
        if (result < 0) {
            fprintf(stderr, "Stormakt AudioOut failed: 0x%x\n", (unsigned)result);
            return NULL;
        }
        index ^= 1;
    }
}
#endif
void soundInit(void) {
    #ifdef STORMAKT_PS4
    if (scePthreadMutexInit(&mixerMutex, NULL, "stormakt-mix") != 0) return;
    sceAudioOutInit();
    int handle=sceAudioOutOpen(ORBIS_USER_SERVICE_USER_ID_SYSTEM,ORBIS_AUDIO_OUT_PORT_TYPE_MAIN,
        0,AudioFrames,48000,ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
    if (handle >= 0) {
        device = handle + 1;
        if (scePthreadCreate(&outputThread, NULL, outputLoop, NULL, "stormakt-audio") != 0) {
            sceAudioOutClose(handle);
            device = 0;
        }
    }
    #else
    SDL_AudioSpec spec={0};
    spec.freq=48000; spec.format=AUDIO_S16LSB; spec.channels=2; spec.samples=1024; spec.callback=render;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    device=SDL_OpenAudioDevice(NULL,0,&spec,NULL,0);
    if (device) SDL_PauseAudioDevice(device,0);
    #endif
}

