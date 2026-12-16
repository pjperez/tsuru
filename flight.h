// Shared simulation and synth. Keep the Windows declarations in their original
// order so the 16 KiB build sees the same translation unit.
static float limit(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}

static unsigned char raw[RAW_SIZE];
static struct {
    float w,h,t,mode;
    float x,bank,dive,wind;
    float score,best,combo,pulse;
    float calm,mark,origin,level;
    int gate[64];
    unsigned char model[MODELS_SIZE];
} g;
#ifdef _WIN32
static int winWidth, winHeight, mouse, mute;
#else
// Match the virtual keys and XInput button bits used by padState and step.
enum { VK_LEFT=37, VK_RIGHT=39, VK_DOWN=40, VK_SPACE=32 };
enum { XINPUT_GAMEPAD_DPAD_LEFT=4, XINPUT_GAMEPAD_DPAD_RIGHT=8,
       XINPUT_GAMEPAD_START=16, XINPUT_GAMEPAD_BACK=32, XINPUT_GAMEPAD_A=4096 };
static int mouse, mute;
#endif
static float target,stick;
static unsigned char key[256];
#ifdef _WIN32
static HWND window;
static void assets(void){
    DECOMPRESSOR_HANDLE d;
    SIZE_T n;
    if(!CreateDecompressor(COMPRESS_ALGORITHM_MSZIP|COMPRESS_RAW,0,&d) ||
       !Decompress(d,paper,sizeof paper,raw,sizeof raw,&n) || n!=sizeof raw)quit(3);
    memcpy(g.gate,raw+OFFSET,256+MODELS_SIZE);
}
#endif

#include "sound.h"

static void start(void){
    g.mode=1;
    g.t=g.bank=g.x=g.dive=g.score=g.combo=g.pulse=g.level=0;
    g.mark=-10;
    play(0);
}
static void trigger(int pause){
    if(g.mode==0 || g.mode==2)start();
    else if(g.mode==3)g.mode=1;
    else if(pause)g.mode=3;
}
static void padState(int buttons,int axis){
    static int previous;
    int pressed=buttons&~previous;
    previous=buttons;
    if(pressed&XINPUT_GAMEPAD_BACK)quit(0);
    if(pressed&(XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_A))trigger(pressed&XINPUT_GAMEPAD_START);
    key[0]=(buttons&XINPUT_GAMEPAD_A)!=0;
    if(buttons&XINPUT_GAMEPAD_DPAD_LEFT)axis=-32767;
    if(buttons&XINPUT_GAMEPAD_DPAD_RIGHT)axis=32767;
    stick=(axis-limit((float)axis,-7000,7000))*(1.f/25768);
    if(stick!=0)mouse=0;
}
#ifdef _WIN32
static void controller(void){
    static int wait;
    XINPUT_STATE pad;
    if(wait){wait--;return;}
    if(XInputGetState(0,&pad)==ERROR_SUCCESS)padState(pad.Gamepad.wButtons,pad.Gamepad.sThumbLX);
    else {padState(0,0);wait=90;}
}
#endif
static void step(float dt){
    float dir;
    int i,b,low,hit;
    if(g.mode==3)return;
    g.wind+=dt;
    if(g.mode!=1)return;
    dir=mouse?limit((target-g.x)*.36f,-1,1):
        (float)((key['D']|key[VK_RIGHT])-(key['A']|key[VK_LEFT]));
    if(!dir)dir=stick;
    g.bank+=(dir-g.bank)*(dt/(.066f+dt));
    g.x=limit(g.x+13*g.bank*dt,-11,11);
    g.dive+=((key[VK_SPACE]|key['S']|key[VK_DOWN]|key[0]|key[1]|key[2])-g.dive)*(dt/(.112f+dt));
    g.pulse*=1-4*dt;
    b=(int)(g.t*.5f);
    g.t+=dt;
    i=(int)(g.t*.5f);
    if(i!=b){
        if(i==52){
            g.mode=2;
            if(g.score>g.best)g.best=g.score;
            play(52);
        }else if(g.gate[i]!=99){
            low=g.gate[i]>16;
            g.origin=(float)(g.gate[i]-32*low);
            hit=(g.x>g.origin-3.63f && g.x<g.origin+3.63f && (g.dive>.5f)==low);
            g.mark=g.t;
            g.pulse=hit?1.f:-1.f;
            g.level=g.combo;
            g.combo=(g.combo+1)*hit;
            g.score+=hit;
            strike(hit);
        }
    }
}
