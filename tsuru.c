// TSURU - native Windows on Arm. There is no asset directory or runtime library.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <initguid.h>
#include <windows.h>
#include <mmsystem.h>
#include <xinput.h>
#include <compressapi.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include "paper.h"

int _fltused;
#pragma function(memset, memcpy)
void *memset(void *p,int v,size_t n){
    unsigned char *b=p;
    while(n--)*b++=(unsigned char)v;
    return p;
}
void *memcpy(void *p,const void *s,size_t n){
    unsigned char *b=p; const unsigned char *r=s;
    while(n--)*b++=*r++;
    return p;
}
static __declspec(noreturn) void quit(int code){
    TerminateProcess(GetCurrentProcess(),code);
    __assume(0);
}
static __declspec(noinline) void check(HRESULT status){
    if(FAILED(status)){
#ifndef CHECK
        MessageBoxW(0,L"Direct3D 11 failed",L"TSURU",MB_ICONERROR);
#endif
        quit(2);
    }
}

#include "flight.h"

static LRESULT CALLBACK events(HWND h,UINT m,WPARAM a,LPARAM b){
    if(m==WM_CLOSE || m==WM_DESTROY)quit(0);
    if(m==WM_SETCURSOR){SetCursor(0);return 1;}
    if(m==WM_KILLFOCUS){
        if(g.mode==1)g.mode=3;
        memset(key,0,sizeof key);
    }
    if(m==WM_MOUSEMOVE || m==WM_LBUTTONDOWN)
        target=(short)b*(22.f/winWidth)-11;
    if(m==WM_LBUTTONDOWN || m==WM_RBUTTONDOWN || m==WM_KEYDOWN){
        if(m==WM_KEYDOWN && (b&0x40000000))return 0;
        if(m!=WM_KEYDOWN)a=m==WM_LBUTTONDOWN?1:2;
        if(a==VK_ESCAPE)quit(0);
        if(a=='M')mute=!mute;
        else if(a=='C')g.calm=1-g.calm;
        else if(a=='R')start();
        else if(a==1 || a==2 || a==13 || a==32 || a==37 || a==39 || a==40 ||
                a=='A' || a=='D' || a=='S' || a=='P'){
            if(a==1)mouse=1;
            if(a==37 || a==39 || a=='A' || a=='D')mouse=0;
            key[a]=1;
            trigger(a=='P');
        }
    }
    if(m==WM_KEYUP && a<256)key[a]=0;
    if(m==WM_LBUTTONUP)key[1]=0;
    if(m==WM_RBUTTONUP)key[2]=0;
    return DefWindowProcW(h,m,a,b);
}

static ID3D11Device *device;
static ID3D11DeviceContext *ctx;
static IDXGISwapChain *swap;
static ID3D11ShaderResourceView *mirror;
static ID3D11RenderTargetView *scene,*display;
static ID3D11DepthStencilView *depth;
static ID3D11Buffer *constants;
static ID3D11PixelShader *paint,*water;
static ID3D11Texture2D *back;

#ifdef CHECK
static void save(const char *name,const void *data,DWORD size){
    DWORD n;
    HANDLE f=CreateFileA(name,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);
    if(!WriteFile(f,data,size,&n,0) || n!=size)quit(21);
    CloseHandle(f);
}
#endif
static __declspec(noinline) void shader(const char *entry,const char *profile,void **out){
    ID3DBlob *code=0,*error=0;
    HRESULT result=D3DCompile(raw,SOURCE_SIZE,0,0,0,entry,profile,0,0,&code,&error);
#ifdef CHECK
    if(FAILED(result)){
        if(error)save("compiler.log",ID3D10Blob_GetBufferPointer(error),(DWORD)ID3D10Blob_GetBufferSize(error));
        quit(12);
    }
#endif
    check(result);
    void *data=ID3D10Blob_GetBufferPointer(code);
    SIZE_T n=ID3D10Blob_GetBufferSize(code);
    check(*entry=='v'?ID3D11Device_CreateVertexShader(device,data,n,0,(ID3D11VertexShader **)out):
                      ID3D11Device_CreatePixelShader(device,data,n,0,(ID3D11PixelShader **)out));
    ID3D10Blob_Release(code);
}
static void graphics(UINT w,UINT h){
    D3D11_TEXTURE2D_DESC tex={0};
    D3D11_BUFFER_DESC bd={sizeof g,D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER};
    D3D11_VIEWPORT vp={0,0,0,0,0,1};
    D3D11_RASTERIZER_DESC rd={D3D11_FILL_SOLID,D3D11_CULL_NONE,0,0,0,0,1};
    ID3D11RasterizerState *rs;
    ID3D11VertexShader *vs;
    ID3D11Texture2D *image,*z;
    g.w=vp.Width=(float)w;g.h=vp.Height=(float)h;
    tex.Width=w;tex.Height=h;
    tex.MipLevels=tex.ArraySize=tex.SampleDesc.Count=1;
    tex.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    tex.BindFlags=D3D11_BIND_RENDER_TARGET;
#ifdef OFFSCREEN
    check(D3D11CreateDevice(0,D3D_DRIVER_TYPE_HARDWARE,0,0,0,0,7,&device,0,&ctx));
    check(ID3D11Device_CreateTexture2D(device,&tex,0,&back));
#else
    static DXGI_SWAP_CHAIN_DESC chain;
    chain.BufferDesc.Width=w;chain.BufferDesc.Height=h;
    chain.BufferDesc.Format=tex.Format;
    chain.SampleDesc.Count=chain.Windowed=1;
    chain.BufferCount=2;chain.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    chain.OutputWindow=window;
    chain.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    check(D3D11CreateDeviceAndSwapChain(0,D3D_DRIVER_TYPE_HARDWARE,0,0,0,0,7,&chain,&swap,&device,0,&ctx));
    check(IDXGISwapChain_GetBuffer(swap,0,&IID_ID3D11Texture2D,(void **)&back));
#endif
    check(ID3D11Device_CreateRenderTargetView(device,(ID3D11Resource *)back,0,&display));
    tex.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
    check(ID3D11Device_CreateTexture2D(device,&tex,0,&image));
    check(ID3D11Device_CreateRenderTargetView(device,(ID3D11Resource *)image,0,&scene));
    check(ID3D11Device_CreateShaderResourceView(device,(ID3D11Resource *)image,0,&mirror));
    tex.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;
    tex.BindFlags=D3D11_BIND_DEPTH_STENCIL;
    check(ID3D11Device_CreateTexture2D(device,&tex,0,&z));
    check(ID3D11Device_CreateDepthStencilView(device,(ID3D11Resource *)z,0,&depth));
    check(ID3D11Device_CreateRasterizerState(device,&rd,&rs));
    ID3D11DeviceContext_RSSetState(ctx,rs);
    ID3D11DeviceContext_RSSetViewports(ctx,1,&vp);
    check(ID3D11Device_CreateBuffer(device,&bd,0,&constants));
    ID3D11DeviceContext_VSSetConstantBuffers(ctx,0,1,&constants);
    ID3D11DeviceContext_PSSetConstantBuffers(ctx,0,1,&constants);
    shader("v","vs_5_0",(void **)&vs);
    shader("p","ps_5_0",(void **)&paint);
    shader("f","ps_5_0",(void **)&water);
    ID3D11DeviceContext_VSSetShader(ctx,vs,0,0);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}
static void draw(void){
    ID3D11DeviceContext_UpdateSubresource(ctx,(ID3D11Resource *)constants,0,0,&g,0,0);
    ID3D11DeviceContext_ClearDepthStencilView(ctx,depth,D3D11_CLEAR_DEPTH,1,0);
    ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&scene,depth);
    ID3D11DeviceContext_PSSetShader(ctx,paint,0,0);
    ID3D11DeviceContext_Draw(ctx,VERTICES,0);
    ID3D11DeviceContext_OMSetRenderTargets(ctx,1,&display,0);
    ID3D11DeviceContext_PSSetShader(ctx,water,0,0);
    ID3D11DeviceContext_PSSetShaderResources(ctx,0,1,&mirror);
    ID3D11DeviceContext_Draw(ctx,3,0);
}
#ifdef CHECK
#include "check.h"
#endif
void WINAPI mainCRTStartup(void){
    static WNDCLASSW wc;
    LARGE_INTEGER clock,last,now;
    MSG msg;
#ifndef CHECK
    int active;
#endif
    float scale,dt;
    assets();
#ifdef OFFSCREEN
    capture();
    quit(0);
#endif
    SetProcessDPIAware();
    winWidth=GetSystemMetrics(0);winHeight=GetSystemMetrics(1);
    wc.hInstance=GetModuleHandleW(0);wc.lpfnWndProc=events;wc.lpszClassName=L"TSURU";
    RegisterClassW(&wc);
    window=CreateWindowExW(0,wc.lpszClassName,wc.lpszClassName,WS_POPUP,0,0,winWidth,winHeight,0,0,wc.hInstance,0);
    if(!window)quit(1);
    scale=limit(1152.f/winHeight,0,limit(1920.f/winWidth,0,1));
    graphics((UINT)(winWidth*scale),(UINT)(winHeight*scale));
    draw();
#ifndef CHECK
    ShowWindow(window,SW_SHOW);
    audioInit();
#endif
    play(52);
    QueryPerformanceFrequency(&clock);QueryPerformanceCounter(&last);
    timeBeginPeriod(1);
    for(;;){
        while(PeekMessageW(&msg,0,0,0,PM_REMOVE))DispatchMessageW(&msg);
#ifdef CHECK
        controls();
#else
        active=GetForegroundWindow()==window;
        if(!active && g.mode!=0){Sleep(40);continue;}
#endif
        QueryPerformanceCounter(&now);
        dt=(float)(now.QuadPart-last.QuadPart)/(float)clock.QuadPart;
        if(dt<.007f){Sleep(1);continue;}
        last=now;
#ifndef CHECK
        if(active)controller();
#endif
        step(limit(syncTime(dt),0,.067f));
#ifndef CHECK
        if(active)audio();
#endif
        draw();
        check(IDXGISwapChain_Present(swap,1,0));
    }
}
