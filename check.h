// Non-shipping checks. Neither target displays a window or opens a sound device.
static void insist(int result,int code){if(!result)quit(code);}
#ifdef OFFSCREEN
static void controls(void){}
static int request[4096],count;
static int times[8192];
static ID3D11Texture2D *staging;
static unsigned char pixels[4096*2400*4];
static HANDLE movie;
static LARGE_INTEGER freq;

#include "simulation.h"
static void soundtrack(int first,int end,int rate,int bot){
    int tick=first<0?first:0,j;
    HANDLE f=CreateFileA("score.pcm",GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);
    DWORD bytes;
    tune();play(52);
    for(;tick<=end;tick++){
        if(!tick)start();
        for(j=0;j<120/rate;j++){
            pilot(bot);mix(pcm[0],400);step(1.f/120);
            if(tick>=first)insist(WriteFile(f,pcm[0],1600,&bytes,0) && bytes==1600,27);
        }
    }
    CloseHandle(f);
}
static void shot(int frame,int n,int mode){
    D3D11_MAPPED_SUBRESOURCE m;
    LARGE_INTEGER a,b;
    char name[64];
    int w=request[0]*4,h=request[1],y;
    DWORD written;
    QueryPerformanceCounter(&a);
    draw();
    ID3D11DeviceContext_CopyResource(ctx,(ID3D11Resource *)staging,(ID3D11Resource *)back);
    check(ID3D11DeviceContext_Map(ctx,(ID3D11Resource *)staging,0,D3D11_MAP_READ,0,&m));
    QueryPerformanceCounter(&b);
    times[n]=(int)((b.QuadPart-a.QuadPart)*1000000/freq.QuadPart);
    if(mode!=2){
        for(y=0;y<h;y++)memcpy(pixels+y*w,(char *)m.pData+y*m.RowPitch,w);
        if(mode==1){
            insist(WriteFile(movie,pixels,w*h,&written,0) && written==(DWORD)(w*h),24);
        }else{
            wsprintfA(name,"frame%d.rgba",10000+frame);
            save(name,pixels,w*h);
        }
    }
    ID3D11DeviceContext_Unmap(ctx,(ID3D11Resource *)staging,0);
}
static void capture(void){
    DWORD bytes;
    HANDLE file=CreateFileA("take.bin",GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
    D3D11_TEXTURE2D_DESC td;
    int w,h,rate,mode,bot,frame,n=0,k,end;
    insist(ReadFile(file,request,sizeof request,&bytes,0) && bytes>=24,20);
    CloseHandle(file);
    count=bytes/4-5;
    w=request[0];h=request[1];rate=request[2];mode=request[3];bot=request[4];
    if(mode==3){sim();return;}
    insist(w>0 && w<=4096 && h>0 && h<=2400 && rate>0 && rate<=120 && 120%rate==0,25);
    if(mode==4){soundtrack(request[5],request[count+4],rate,bot);return;}
    movie=GetStdHandle(STD_OUTPUT_HANDLE);
    graphics(w,h);
    ID3D11Texture2D_GetDesc(back,&td);
    td.Usage=D3D11_USAGE_STAGING;td.BindFlags=0;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    check(ID3D11Device_CreateTexture2D(device,&td,0,&staging));
    QueryPerformanceFrequency(&freq);
    end=request[count+4];
    frame=request[5]<0?request[5]:0;
    g.wind=8+(float)frame/rate;
    for(;frame<=end;frame++){
        if(frame==0)start();
        if(mode==2?frame>=request[5]:frame==request[5+n]){
            insist(n<8192,26);
            shot(frame,n++,mode);
        }
        for(k=0;k<120/rate;k++){pilot(bot);step(1.f/120);}
    }
    save("times.bin",times,4*n);
}
#else
static void controls(void){
    static int phase;
    static float when;
    if(g.wind<when)return;
    when=g.wind+.2f;
    switch(phase++){
    case 0: PostMessageW(window,WM_KEYDOWN,'A',1);break;
    case 1: insist(g.mode==1 && g.x<-.7f,41);PostMessageW(window,WM_KEYUP,'A',0);
            PostMessageW(window,WM_KEYDOWN,VK_RIGHT,0);PostMessageW(window,WM_KEYDOWN,VK_SPACE,0);break;
    case 2: insist(g.bank>.5f && g.dive>.6f,42);PostMessageW(window,WM_KEYUP,VK_RIGHT,0);
            PostMessageW(window,WM_KEYUP,VK_SPACE,0);break;
    case 3: insist(g.dive<.3f,43);PostMessageW(window,WM_KEYDOWN,'P',0);when=g.wind;break;
    case 4: insist(g.mode==3,44);PostMessageW(window,WM_KEYDOWN,'P',0);break;
    case 5: insist(g.mode==1,45);PostMessageW(window,WM_LBUTTONDOWN,1,winWidth/10);break;
    case 6: insist(g.bank<-.5f && g.dive>.6f,46);PostMessageW(window,WM_LBUTTONUP,0,0);
            PostMessageW(window,WM_KEYDOWN,'R',1);break;
    case 7: insist(g.t<.3f && g.dive<.01f,47);PostMessageW(window,WM_KEYDOWN,'D',1);
            PostMessageW(window,WM_KILLFOCUS,0,0);when=g.wind;break;
    case 8: insist(g.mode==3 && !key['D'],50);PostMessageW(window,WM_KEYDOWN,VK_RETURN,1);
            PostMessageW(window,WM_KEYDOWN,'M',1);PostMessageW(window,WM_KEYDOWN,'C',1);break;
    case 9: insist(g.mode==1 && mute && g.calm,51);PostMessageW(window,WM_KEYDOWN,VK_ESCAPE,1);break;
    default: quit(48);
    }
}
#endif
