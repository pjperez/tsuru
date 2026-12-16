// WebAssembly host. All game state, scoring and synthesis come from TSURU.
#include "../paper.h"
static void quit(int status);
#include "../flight.h"

#define API(name) __attribute__((export_name(#name)))

_Static_assert(sizeof g==320+MODELS_SIZE, "Unexpected Flight layout");
_Static_assert(OFFSET+256+MODELS_SIZE+8*960==RAW_SIZE, "Unexpected asset layout");
static short samples[2*BLOCK];

API(assets) void *assets(void) { return raw+OFFSET; }
API(init) void *init(void) {
    __builtin_memcpy(g.gate, raw+OFFSET, sizeof g.gate);
    __builtin_memcpy(g.model, raw+OFFSET+sizeof g.gate, sizeof g.model);
    tune();
    play(52);
    return &g;
}

static void clearKeys(void) {
    __builtin_memset(key,0,sizeof key);
    stick=0;
    mouse=0;
}

// A browser tab cannot be closed by the game. Escape and Back return to the title.
static void quit(int status) {
    (void)status;
    clearKeys();
    g.mode=g.t=g.x=g.bank=g.dive=g.pulse=g.combo=g.score=0;
    g.mark=-10;
    play(52);
}
API(blur) void blur(void) {
    if(g.mode==1) g.mode=3;
    clearKeys();
}
API(button) void button(int code,int down) {
    if(code<1 || code>=256) return;
    if(!down) { key[code]=0; return; }
    switch(code){
    case 27: quit(0); return;
    case 'M': mute=!mute; return;
    case 'C': g.calm=1-g.calm; return;
    case 'R': clearKeys(); start(); return;
    case 1: mouse=1; break;
    case VK_LEFT: case VK_RIGHT: case 'A': case 'D': mouse=0; break;
    }
    key[code]=1;
    trigger(code=='P');
}
API(steer) void steer(float x,int select) {
    target=limit(x,-11,11);
    if(select) mouse=1;
}
API(pad) void pad(int buttons,int axis) { padState(buttons,axis); }
API(advance) void advance(float dt) { step(limit(dt,0,.067f)); }
API(audio) short *audio(int count) {
    if(count<=0 || count>BLOCK) return 0;
    mix(samples,count);
    submitted+=count;
    return samples;
}
