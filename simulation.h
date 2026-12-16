// A keyboard player: begin steering on sight of the next gate, fold late.
static void pilot(int bot){
    int bar=(int)(g.t*.5f)+1;
    float delta;
    int gate=g.gate[bar];
    int low=gate>16;
    key['D']=key['A']=key['S']=0;
    if(bot==3 || bot==4){key[bot==3?'A':'D']=1;return;}
    if(bot==0 || g.mode!=1 || gate==99)return;
    if(2*bar-g.t>(bot==2?1.25f:1.82f))return;
    delta=gate-32*low-g.x-g.bank*.85f;
    key['D']=delta>.12f;key['A']=delta<-.12f;
    key['S']=low && 2*bar-g.t<.86f;
}
static int runs[1024],pos;
static void sim(void){
    const int rates[]={30,60,90,120,144};
    int i,bot,k,rate;
    float prev;
    for(i=0;i<5;i++)for(bot=0;bot<=2;bot++){
        rate=rates[i];
        start();
        for(k=0;k<rate*106 && g.mode==1;k++){
            pilot(bot);
            step(1.f/rate);
        }
        runs[pos++]=rate;runs[pos++]=bot;runs[pos++]=(int)g.score;runs[pos++]=k;
        insist(g.mode==2,31);
        if(!bot)insist(g.score<20,32);
        else insist(g.score==40,33);
    }
    start();
    key['D']=1;key['A']=key['S']=0;
    for(i=0;i<60;i++)step(1.f/60);
    insist(g.x==11 && g.bank>.95f,34);
    key['A']=key['S']=1;key['D']=0;
    for(i=0;i<60;i++)step(1.f/60);
    insist(g.x<0 && g.bank<-.95f && g.dive>.99f,35);
    prev=g.x;g.mode=3;step(.02f);
    insist(g.x==prev,36);
    start();insist(!g.score && !g.t && !g.dive && !g.x && g.best==40,37);
    memset(key,0,sizeof key);
    padState(XINPUT_GAMEPAD_START,0);insist(g.mode==3,38);
    padState(0,0);padState(XINPUT_GAMEPAD_A,32767);
    for(i=0;i<20;i++)step(.01f);
    insist(g.mode==1 && g.dive>.7f && g.x>1.55f,39);
    padState(XINPUT_GAMEPAD_DPAD_LEFT,0);insist(stick<-.95f && !key[0],40);
    padState(0,-3700);insist(stick==0,49);
#ifdef _WIN32
    save("sim.bin",runs,pos*4);
#endif
}
