// Eight continuous phase voices. The score advances on the sample clock, not the render clock.
#define RATE 48000
#define BLOCK 768
#define QUEUE 4
#define SCORE (raw+OFFSET+256+MODELS_SIZE)
#ifdef _WIN32
static HWAVEOUT out;
static WAVEHDR headers[QUEUE];
static short pcm[QUEUE][2*BLOCK];
static int cursor, pending, slot;
#else
static int cursor, pending;
#endif
static unsigned submitted,downbeat;
static float sine[4096],pitch[128];
static float phase[8],frequency[8],amp[8],env[8];
static const float patch[8][4]={
    // level, decay/sample, attack, FM index
    {.288f,.999965f,.005f,.093f},
    {.088f,.999989f,.0004f,.135f},{.088f,.999989f,.0004f,.135f},{.088f,.999989f,.0004f,.135f},
    {.153f,.999865f,.026f,.4f},{.18f,.999965f,.002f,.062f},
    {.092f,.999929f,.013f,.18f},{.15f,.999948f,.015f,.235f}
};
static float kick,snap,hats,drum,splash,sub,air,noise,volume,harmony;
static float echo[18000],room[8][3391],damp[8],reflection;
static const unsigned short length[8]={1511,1789,2027,2237,2467,2683,3011,3391};
static int delayPos,head[8];
static unsigned seed;
static void tune(void){
    int i;
    float s=0,c=1,k=.697668f;
    for(i=0;i<4096;i++){
        sine[i]=s;
        s+=c*.0015339808f;
        c-=s*.0015339808f;
    }
    for(i=0;i<128;i++){pitch[i]=k;k*=1.0594631f;}
}
#define sinet(x) sine[((int)(x))&4095]
static void play(int bar){cursor=bar*96000;pending=0;downbeat=submitted;}
static void strike(int hit){pending=hit?1:-1;}
static void mix(short *dst,int count){
    while(count--){
        int j,i=cursor/6000;
        unsigned char *row=SCORE+i;
        float w[2]={0},dry=0,bass=0,late=echo[delayPos],sum=0;
        float n,q,hit,gain;
        if(cursor%6000==0){
            unsigned d=row[7*960];
            for(j=0;j<7;j++)if(row[j*960]){
                frequency[j]=pitch[row[j*960]&127];
                env[j]=row[j*960]>127?.55f:1;
            }
            if(d&1){kick=1;drum=0;}
            if(d&18)snap=d&2?1:.43f;
            if(d&12)hats=d&4?1:.4f;
            if(d&32)splash=1;
        }
        if(pending){
            if(pending>0){
                env[7]=1;
                frequency[7]=pitch[24+SCORE[(i&~15)+960*(1+((int)g.score%3))]];
            }else sub=1;
            pending=0;
        }
        if(++cursor==60*96000)cursor=52*96000;
        seed=1664525*seed+1013904223;
        n=(int)seed*(1.f/2147483648.f);
        air+=.11f*(n-air);
        harmony+=.000063f*((g.combo>=4)-harmony);
        for(j=0;j<8;j++){
            float a=env[j],b=amp[j]+(a-amp[j])*patch[j][2];
            float t=phase[j]+frequency[j];
            float bend=sinet(cursor*.036f+j*623);
            float fm=sinet(t*2+bend*296)*b*patch[j][3];
            float note=b*patch[j][0]*(sinet(t+fm*4096)+.47f*sinet(t+bend*1030+fm*3100));
            amp[j]=b;
            env[j]=a*patch[j][1];
            phase[j]=t>=4096?t-4096:t;
            if(j==4)note+=b*b*.055f*sinet(t*3+fm*7400);
            if(j==5)note+=b*harmony*.087f*sinet(t*2+fm*5400);
            if(j==0)bass=note;
            else{dry+=note;w[j&1]+=.19f*note;}
        }
        echo[delayPos]=dry+.36f*late;
        if(++delayPos==18000)delayPos=0;
        w[0]+=late*.34f;
        for(j=0;j<8;j++){
            float *p=room[j]+head[j],a=*p;
            damp[j]+=.41f*(a-damp[j]);
            sum+=damp[j];
            *p=dry+late*.21f+.815f*(reflection-damp[j]);
            w[j&1]+=.166f*a;
            if(++head[j]==length[j])head[j]=0;
        }
        reflection=sum*.25f;
        q=kick*kick;
        drum+=4.44f+19*q*q*q;
        hit=kick*(.58f*sinet(drum)+.065f*q*q*n)+.26f*snap*(n-air+.65f*sinet(cursor*16.f));
        hit+=.092f*hats*(n-noise)+.16f*air*(.37f*g.dive+sub+splash);
        noise=n;
        hit+=sub*.47f*sinet(cursor*3.1f);
        kick*=.99984f;snap*=.99972f;hats*=.99922f;sub*=.99986f;splash*=.999975f;
        volume+=.002f*((mute?0:1)-volume);
        gain=1-.48f*q;
        for(j=0;j<2;j++){
            float y=(hit+(bass+dry+w[j])*gain)*volume;
            *dst++=(short)(y*7080/(1+.23f*y*y));
        }
    }
}
#ifdef _WIN32
static void audioInit(void){
    static const WAVEFORMATEX fmt={WAVE_FORMAT_PCM,2,RATE,4*RATE,4,16};
    tune();
    if(waveOutOpen(&out,WAVE_MAPPER,&fmt,0,0,0)){
        out=0;
        MessageBoxW(window,L"No audio output",L"TSURU",0);
    }
}
// Pull the smooth frame clock towards the audible playhead, never the write cursor.
static float syncTime(float dt){
    MMTIME m;
    m.wType=TIME_SAMPLES;
    if(out && g.mode==1 && !waveOutGetPosition(out,&m,sizeof m) && m.wType==TIME_SAMPLES){
        float drift=(int)(m.u.sample-downbeat)*(1.f/RATE)-g.t-dt;
        dt+=limit(drift*.085f,-dt*.12f,dt*.12f);
    }
    return dt;
}
static void audio(void){
    if(!out || g.mode==3)return;
    for(int left=QUEUE;left>0;left--){
        WAVEHDR *h=headers+slot;
        if(h->dwFlags&WHDR_INQUEUE)return;
        if(!h->lpData){
            h->lpData=(char *)pcm[slot];
            h->dwBufferLength=sizeof pcm[slot];
            if(waveOutPrepareHeader(out,h,sizeof *h))quit(8);
        }
        mix(pcm[slot],BLOCK);
        if(waveOutWrite(out,h,sizeof *h))quit(9);
        submitted+=BLOCK;
        slot=(slot+1)%QUEUE;
    }
}
#endif
