// TSURU's lake.hlsl in GLSL ES. The build shares this section across stages.
// Flight is the original 3,552-byte C struct. The renderer reuses Origin, an
// unused shader input, for the touch caption scale while copying the header.
precision highp float;
precision highp int;
layout(std140) uniform Flight {
  float Width, Height, Time, Mode;
  float X, Bank, Dive, Wind;
  float Points, Best, Chain, Pulse;
  float Calm, Mark, TextScale, Level;
  ivec4 Gates[16];
  vec4 Paper[@PAPER];
  ivec4 Face[@TRI];
  vec4 Box[@BOX*2];
  uvec4 Strokes[2*@GLYPHS];
  uvec4 Words[16];
};

float Hash(float t){return fract(sin(t*13.51)*4271.7);}
float Noise(vec2 a){
  vec4 b=fract(sin(dot(floor(a),vec2(1,131))+vec4(0,1,131,132))*3183.1);
  a=fract(a);a=a*a*(3.-2.*a);
  vec2 c=mix(b.xz,b.yw,a.x);
  return mix(c.x,c.y,a.y);
}
vec2 Turn(vec2 q,float a){return q*cos(a)+vec2(-q.y,q.x)*sin(a);}
vec3 Cube(vec2 q,int i){
  vec3 a=vec3(q,i%2)*2.-1.;
  return i<2?a:i<4?a.zxy:a.yzx;
}


// The original fades include descending edges, undefined for GLSL smoothstep.
float ramp(float a,float b,float x){
  float t=clamp((x-a)/(b-a),0.,1.);
  return t*t*(3.-2.*t);
}
float saturate(float t){return clamp(t,0.,1.);}

vec2 Size;
float Aspect;
float Lens;
float Tilt;
bool Title;
float Intro;
vec3 Eye;
vec2 Offset;
float Chase;
float Travel;
float Night;
float Dusk;
vec2 Sun;
vec3 Ink;
vec3 Lacquer;
vec3 Gold;
vec3 Fog;
float Age;
float Last;
float Orbit;
float Festival;
void lights(){
  Size=vec2(Width,Height);
  Aspect=Width/Height;
  Lens=.91*min(1.,Aspect);
  Tilt=.032*Bank*(1.-Calm);
  Title=Mode==0.;
  Intro=ramp(1.36,0.,Time);
  Eye=vec3(X*.95-.45*Bank*(1.-Calm)+.4*sin(.34*Wind)*Intro,3.46-Dive*2.18-.81*Intro,0.);
  Offset=vec2(.005*X,.024-.064*Dive-.082*Intro);
  Chase=4.55+.32*Dive;
  Travel=Time<2.?3.8625*Time*Time:Time*18.-20.55;
  Night=ramp(24.,42.,Time)-ramp(68.,94.,Time);
  Dusk=4.*Night*(1.-Night);
  Sun=vec2(.274*cos(Time*.052),.267+.04*Night+.038*sin(Time*.131));
  Ink=vec3(.008,.055,.094);
  Lacquer=vec3(.78,.102,.054);
  Gold=vec3(1.,.715,.26);
  Fog=mix(vec3(1.,.764,.562),vec3(.292,.366,.61),Night)+Dusk*vec3(.25,-.112,.013);
  Age=Time-Mark;
  Last=ramp(98.,104.,Time);
  Orbit=ramp(25.,32.,Time)-ramp(34.,40.,Time);
  Festival=ramp(52.,60.,Time)-ramp(66.,72.,Time);
}
float GateZ(int bar){return Chase+36.*float(bar)-20.55-Travel;}
vec2 Ray(vec2 xy){return Turn((xy/Size-.5)*vec2(Aspect,-1.)-Offset,-Tilt)/Lens;}

// @vertex
flat out vec4 Tint;
out vec3 World;
out vec2 UV;

// Each quad has a second, vertically mirrored copy. The depth buffer
// resolves real and reflected geometry together before we displace water.
void main(){
  int id=gl_VertexID;
  Tint=vec4(0);
  World=vec3(0);
  UV=vec2(0);
  gl_Position=vec4(0,0,2,1);
  lights();
  // Draw the sky last to reject fragments already covered by geometry.
  if(id>=@SCENE){
    id-=@SCENE;
    gl_Position=vec4(vec2(id&2,(id<<1)&2)*vec2(2,-2)+vec2(-1,1),.99998,1);
    return;
  }
  int i=id/12,k=id%6;
  float reflection=id%12<6?1.:-1.;
  int corner=k<3?k:k==3?2:k==4?1:3;
  vec2 q=vec2(corner%2,corner/2);
  vec3 pt=vec3(0),color=Ink;
  float kind=1.;
  if(i<@ISLANDS){
    int n=i/512;
    int j=i%512;
    float side=n%2!=0?1.:-1.;
    float tile=floor(Travel/30.)+float(n/2)-1.;
    float seed=tile*3.+side;
    float a=Hash(seed),b=Hash(seed+7.2),c=Hash(seed+.9);
    float radius=6.+9.*c;
    float tall=2.+32.*a*a;
    bool temple=b<.126;
    if(temple)tall=3.+6.*c;
    vec3 base=vec3(side*(14.+radius+20.*b),0.,30.*tile-Travel+13.*b);
    if(j<448){
      bool tree=j>=256;
      int index=tree?(j-256)/6:j%32;
      float u=(float(index)+(tree?0.:q.x))*.19634954;
      float f=tree?float(3+index%6)*.125:((float(j/32)+q.y)*.125);
      float rough=.1*sin(7.*u+seed)+.12*cos(3.*u+seed)+.06*sin(11.*u+f*3.)+.05*cos(29.*f+u*5.);
      float r=radius*(1.-f*f*.9)*(1.+rough);
      pt=vec3(r*cos(u)+f*tall*(c-.5)*.46,f*tall*(1.+rough*.25),r*sin(u));
      color=vec3(.075,.166,.184)*(.74+.46*f);
      kind=2.;
      if(tree){
        float m=float((j-256)%6);
        float h=1.3+Hash(float(index)*53.+seed)*5.;
        pt.x+=(q.x-.5)*h*(.48-.055*m)*(1.-.96*q.y)+.03*m;
        pt.y+=h*(.13*m+.37*q.y-.2);
        color=Ink*(.6+.5*f);
        kind=1.;
      }
    }else{
      if(!temple)return;
      j-=448;
      int floorNum=j/12;
      vec3 box=Cube(q,j%6);
      float w=2.35-.21*float(floorNum);
      bool roof=j%12>=6;
      pt=box*vec3(w,.84,w);
      if(roof){
        pt=box*vec3(w+1.,.5,w+1.);
        pt.xz*=1.-.27*box.y;
        pt.y+=1.2;
      }
      if(floorNum==5)pt=box*vec3(.12,1.7,.12);
      pt.y+=float(floorNum)*2.1+tall;
      pt.x+=tall*(c-.5)*.46;
      if(!roof && floorNum!=5)kind=6.;
    }
    pt+=base;
  }else if((i-=@ISLANDS)<@SHRINES){
    int n=i/768;
    int j=i%768;
    bool outer=n>=5;
    int bar=int(Time*.5)+n;
    if(outer){
      bar=int(Time)+n-5;
      if(bar<80 || bar>97)return;
    }
    int gate=outer?0:Gates[min(bar,63)/4][bar%4];
    bool low=gate>16;
    float z=outer?Chase+(float(bar)-Time)*18.:GateZ(bar);
    if(gate==99 || z<0. || (Title && n!=1))return;
    float side=j%2!=0?1.:-1.;
    int index=j/12;
    if(index<@BOX){
      vec4 a=Box[2*index],b=Box[2*index+1];
      if(b.z==4. && (low || outer))return;
      vec3 cube=Cube(q,(j/2)%6);
      pt=vec3(a.xy,b.x)+vec3(a.zw,b.y)*cube;
      if(b.w==1.)pt.x-=.049*pt.y;
      if(b.w==2.)pt.y+=.00245*pt.x*pt.x*pt.x;
      pt.x*=side;
      color=b.z==0.?Ink:b.z==2.?Gold:Lacquer;
      if(b.z==3.){color=vec3(1.,.69,.29);kind=3.;}
    }else{
      j-=12*@BOX;
      float u=(float(j/8)+q.x)/24.;
      float f=(float(j%8)+q.y)*.125;
      if(j>=192){
        if(j>=220 || low)return;
        float t=float((j-192)/4);
        float b=float(j%4)+q.y;
        float x=(t-3.)*.77;
        pt=vec3(x+q.x*.095+.07*sin(3.*b),4.35+.042*x*x-.099*b,.022*b*sin(Wind*6.+t));
        color=vec3(1.,.96,.72);
        kind=3.;
      }else if(!low){
        float t=2.*u-1.;
        pt=vec3(t*3.8,4.34+.6*t*t+f*.056,0.);
        color=Gold*.67;
      }else{
        float x=(u-.5)*7.48;
        pt=vec3(x,5.05-f*(3.58+.068*cos(6.*x+5.*Wind)),f*f*(.32+.21*sin(x*5.+Wind*6.)));
        kind=4.;
        color=Lacquer;
      }
    }
    UV=pt.xy;
    if(outer){
      pt*=vec3(3.9,3.,3.);
      if(kind==1.)color*=.66;
    }else{
      float lift=ramp(Chase,1.,z);
      if(low)pt.y+=lift*4.6;
      else if(pt.y<1.6)pt.y-=lift*1.6;
      if(Pulse<0. && z<Chase)pt.x+=sign(pt.x)*lift*5.;
    }
    pt+=vec3(gate-(low?32:0),0,z);
  }else if((i-=@SHRINES)<@FLOCK){
    int n=i/@TRI;
    int part=i%@TRI;
    ivec4 tri=Face[part];
    bool trail=n>160;
    int j=trail?13:tri[k%3];
    float side=trail?(n==161?-1.:1.):(k<3?-1.:1.);
    if(trail)n=0;
    float r=Hash(float(n));
    float flap=sin(Wind*(4.+r*3.)+float(n)*7.);
    pt=Paper[j].xyz;
    UV=pt.xz;
    float fold=n==0?Dive:0.;
    if(j>=12){
      pt.x-=.16;
      pt.xy=Turn(pt.xy,(.31*flap+.076)*(1.-fold)-.22*fold);
      pt.xz=Turn(pt.xz,-.87*fold);
      pt.x+=.16;
    }
    pt.x*=side;
    color=vec3(.43+.061*float(tri.w),.014+.00185*float(tri.w)*float(tri.w),.038+.00049*float(tri.w)*float(tri.w));
    kind=5.;
    if(n==0){
      if(j==9)pt.x+=.175;
      pt.xy=Turn(pt.xy,-Bank*.5+.043*flap);
      pt.xz=Turn(pt.xz,-.95*Intro-Bank*.22);
      pt+=vec3(X-1.05*Intro,2.15+.085*flap-1.74*Dive-.47*Intro,Chase);
      if(tri.w==11 || Points==40.)color=Gold*float(tri.w)*.116;
      if(trail){
        if(Title)return;
        float t=(float(part)+q.y)/float(@TRI)*(1.-Intro);
        pt+=vec3((q.x-.5)*.047*(1.-t)+t*(.086*cos(t*9.-Wind*7.)-.94*Bank),t*(.158*sin(t*8.-Wind*7.+side)-.26),-2.28*t);
        color=Chain>=8.?Gold:Lacquer;
        kind=3.;
      }
    }else if(n<=8){
      bool lost=float(n)>Chain;
      if(lost && (float(n)>Level || Age>1.))return;
      float pair=float((n-1)/2);
      float signX=n%2!=0?1.:-1.;
      float leave=lost?Age*Age*9.:0.;
      float emerge=lost || float(n)!=Chain?1.:ramp(0.,.57,Age);
      pt.xy=Turn(pt.xy,-Bank*.45);
      pt=pt*.29*emerge+vec3(X-Bank*(.16*pair+.28)+signX*((1.92+.66*pair)*emerge+leave),1.72+.113*flap+.24*pair+leave-Dive,5.17+.43*pair);
      color=vec3(1.,.915,.723)*(.51+.056*float(tri.w));
    }else{
      float e=float(n)*.4+.43*Wind;
      float h=Hash(float(n*5));
      float a=Wind*.59+float(n)*.103;
      vec2 arc=vec2(cos(a),sin(a));
      float z=33.+21.*r;
      vec3 route=vec3(35.*sin(e*.15)+r*14.,9.+6.*sin(e*.33)+h*5.,60.+31.*cos(e*.15));
      route=mix(route,Eye+z*vec3(Sun+arc*(.14+.08*r),1.),Orbit);
      route=mix(route,vec3(7.*arc.x,1.+11.*r+arc.y*2.,17.+7.*arc.y),Last);
      pt.xz=Turn(pt.xz,.93-Last*arc.y);
      pt.xy=mix(pt.xy,Turn(pt.xy,a),Orbit);
      pt=route+pt*(.32+.08*Last);
      color=mix(Ink,Gold,Last);
      kind=1.;
    }
  }else{
    i-=@FLOCK;
    float a=Hash(float(i+4)),b=Hash(float(i*5)),c=Hash(float(i*3));
    float z=fract(a-Travel/92.)*92.;
    pt=vec3((b-.5)*39.+sin(Wind+float(i)),.15+(6.+Night*17.)*c*c+.13*sin(float(i)+Wind*3.),z);
    float s=(.042+.039*Night)*ramp(.15,3.,z);
    color=Gold;
    kind=3.;
    if(i>=96 && i<348){
      float glow=Festival*ramp(3.,15.,z);
      s+=.43*glow;
      pt.y+=Festival*(Time*.43-24.);
      pt.x+=Festival*6.*sign(b-.5);
      pt.y=max(.32,pt.y);
      kind=7.;
      UV=q-.5;
      pt.xy+=Turn(UV*vec2(.8,1.15),.17*sin(Wind+float(i)))*s;
    }else if(i<96){
      if(Age>1. || Title || Calm>0.)return;
      pt=vec3(X+sin(float(i))*(.74+Age*6.),1.7+(c-.25)*(.6+Age*6.),Chase+Age*(b-.66)*8.);
      pt.xy+=Turn((q-.5)*vec2(1.,.47),float(i)+Wind*4.)*.084*(1.-Age);
      if(Pulse<0.)color=Lacquer;
    }else{
      pt.xy+=Turn((q-.5)*vec2(1.,.6),float(i)+Wind*2.)*s;
    }
  }
  pt.y=max(0.,pt.y);
  World=pt;
  Tint=vec4(color,reflection*kind);
  pt.y*=reflection;
  pt-=Eye;
  gl_Position=vec4((Turn(pt.xy*Lens,Tilt)+pt.z*Offset)*vec2(2./Aspect,2.),pt.z*.99996-.17,pt.z);
  gl_Position.z=2.*gl_Position.z-gl_Position.w;
  gl_Position.y=-gl_Position.y;
}

// @scene
flat in vec4 Tint;
in vec3 World;
in vec2 UV;
out vec4 Pixel;
vec3 Sky(vec2 r){
  float dist=length(r-Sun);
  vec3 zenith=mix(vec3(.08,.384,.48),vec3(.009,.017,.085),Night);
  vec3 c=mix(Fog,zenith,ramp(.04,.625,r.y));
  vec2 s=r*vec2(4.,32.)+vec2(.035*Wind,0.);
  float m=Noise(s)+.5*Noise(2.1*s)+.25*Noise(4.*s)+.125*Noise(s*8.);
  vec3 light=mix(vec3(1.,.78,.45),vec3(.47,.76,1.),Night);
  c+=light*exp(-dist*5.)*.54;
  c+=.28*light*ramp(1.,1.45,m);
  c+=Night*.66*ramp(.951,1.,Noise(r*188.));
  vec3 disk=mix(vec3(1.,1.,.81),vec3(.93,1.,1.),Night);
  c=mix(c,disk,ramp(.117,.115,dist));
  float eclipse=length(r-Sun-vec2((Time-34.)*.034,0.));
  c=mix(c,zenith,ramp(.111,.109,eclipse)*ramp(.12,.116,dist));
  c+=light*exp(-abs(dist-.116)*109.)*.19;
  c=mix(c,Fog,.36*ramp(1.14,1.47,m));
  for(int i=0;i<4;i++){
    float x=r.x*(3.+float(i))+Eye.x*(.004+.005*float(i))+float(i)*47.;
    float h=.008+(.25-.048*float(i))*pow(Noise(vec2(x,2.)),2.);
    h+=.084*Noise(vec2(x*2.6,3.))+.035*Noise(vec2(x*7.,4.))+.024*Noise(vec2(x*21.,5.));
    vec3 rock=mix(Ink,Fog*vec3(.57,.98,1.33),saturate(.79-.18*float(i)+.46*exp(-r.y*16.)));
    rock+=light*.52*exp(-dist*5.);
    c=mix(c,rock,ramp(h+.001,h-.001,r.y));
  }
  return c;
}
void main(){
  lights();
  vec2 r=Ray(gl_FragCoord.xy);
  vec3 w=World;
  // Derivatives need all lanes, including the sky.
  vec3 face=cross(dFdy(w),dFdx(w));
  float k=abs(Tint.w);
  vec3 farSky=vec3(0.);
  if(k==0. || w.z>87.)farSky=Sky(vec2(r.x,abs(r.y)));
  if(k==0.){Pixel=vec4(farSky,r.y>0.?1.:0.);return;}
  vec3 color=Tint.rgb;
  // Fall back to ambient light for invalid or degenerate normals.
  float area=dot(face,face);
  vec3 normal=vec3(0.);
  if(area>1e-20 && area<1e20)normal=face*(sign(Tint.w)*inversesqrt(area));
  if(k==2.)color*=.82+.38*normal.x+.28*Noise(w.xy*vec2(2.,.4));
  if(k==1.)color*=.74+.22*normal.x+.17*normal.y;
  if(k==6. && fract(w.y/2.1)<.55 && fract((w.x+w.z)*1.4)<.55)color=Gold*(.56+.38*Night);
  if(k==7.){
    vec2 l=UV;
    if(.53-abs(l.x)-l.y*l.y*.5<0.)discard;
    color=mix(vec3(1.,.214,.027),vec3(1.,1.,.61),saturate(1.15-1.59*length(l+vec2(0.,.22))));
    color*=abs(l.y)>.443?.39:.94+.06*cos(l.y*62.);
  }
  if(k==4.){
    float u=abs(fract(UV.x/2.43+.5)-.5);
    color*=.73+.25*sin(w.x*5.+Wind*6.);
    if(u>.49 || abs(UV.y-1.77)<.03)color=Gold;
    if(u<.292 && abs(UV.y-2.22-u*2.)<.155){color=vec3(1.,.93,.73);k=3.;}
  }
  if(k<3. || k==4.)color*=1.-.42*Night;
  if(k==5.){
    float u=UV.x-UV.y*.5;
    if(abs(u-1.1)<.026 || u>1.38)color=Gold;
    color+=vec3(.19,.22,.04)*max(Pulse,0.);
  }
  vec3 mist=Fog*vec3(.78,.99,1.22)+Gold*.48*exp(-5.*length(r-Sun));
  float haze=(1.-exp(-max(0.,w.z-9.)*.009))*(.71+.45*exp(-w.y*.22));
  color=mix(color,mist,haze);
  color=mix(color,farSky,ramp(87.,138.,w.z));
  Pixel=vec4(color,Tint.w>0.?1.:0.);
}
// @water
uniform highp sampler2D Lake;
out vec4 Pixel;
int Char(int row,int i){
  return int(Words[row*2+i/16][(i/4)%4]>>(8*(i%4)))&255;
}
// One analytic stroke at a time, evaluated only inside the current letter.
float Type(int row,vec2 t,float h,float spacing,float weight){
  float px=h*min(Width,Height)/14.;
  vec2 q=t/px;
  int n=Char(row,0);
  q+=vec2(float(n)*spacing*.5,7.);
  if(q.y< -3. || q.y>17. || q.x<0. || q.x>=float(n)*spacing)return -12.;
  int index=int(q.x/spacing);
  q.x+=5.-(float(index)+.5)*spacing;
  int letter=Char(row,index+1);
  if(letter==255)return -12.;
  if(letter>=100){
    int value=int(letter>=102?Best:Points);
    letter=letter%2!=0?value%10:value/10;
  }
  float d=100.;
  for(int i=0;i<16;i++){
    uint a=Strokes[letter*2+i/8][(i/2)%4]>>(16*(i%2))&65535u;
    if(a==0u)break;
    vec4 l=vec4((uvec4(a)>>uvec4(12,8,4,0))&15u);
    vec2 b=l.zw-l.xy,e=q-l.xy;
    d=min(d,length(e-b*saturate(dot(e,b)/dot(b,b))));
  }
  return (weight-d)*px;
}
void main(){
  lights();
  vec2 xy=vec2(gl_FragCoord.x,Height-gl_FragCoord.y),r=Ray(xy);
  vec4 col=texelFetch(Lake,ivec2(xy),0);
  vec3 c=col.rgb;
  if(col.a<.5){
    float d=Eye.y/max(.01,-r.y);
    vec2 w=vec2(Eye.x+r.x*d,d);
    vec2 q=vec2(w.x+.23*Wind,(w.y+Travel)*2.-.28*Wind);
    float a=Noise(q*.61)+.5*Noise(q*1.86)+.25*Noise(q*4.)-.875;
    vec2 ripple=vec2(a*.24,a)*Height*min(.099,.015-r.y*.17);
    vec4 ref=texelFetch(Lake,ivec2(clamp(xy+ripple,vec2(0),Size-1.)),0);
    if(ref.w<.5)c=ref.rgb;
    c=mix(c,vec3(.019,.18,.212)*(1.-.76*Night),.105-r.y*.78);
    vec2 e=vec2(r.x,-r.y)-Sun;
    c+=exp(-12.*abs(e.x))*ramp(.25,.5,a)*Gold;
    float tail=Chase-d;
    float wake=abs(abs(w.x-X+Bank*tail*.52)-.17-tail*.44+a*.25);
    c+=Dive*saturate(tail*6.)*exp(-15.*wake)*.50;
  }
  int next=int(Time*.5)+1;
  int gate=Gates[next/4][next%4];
  float z=GateZ(next);
  vec2 l=abs(Eye.xy+z*r-vec2(Title?0:gate>16?gate-32:gate,0))-vec2(3.14,4.22);
  c+=vec3(.94,.47,.17)*(.084+.185*Night)/(.24+dot(l,l));
  vec2 uv=xy/Size-.5;
  c=mix(vec3(dot(c,vec3(.22,.69,.09))),c,1.16);
  c*=1.-.54*dot(uv,uv);
  c+=min(0.,Pulse)*(1.-Calm)*dot(uv,uv)*vec3(-.82,.7,.84);
  bool flying=Mode==1.;
  bool top=uv.y<0.;
  int word=Title?0:Mode==3.?5:3;
  float y=.137,h=.092,space=24.,weight=.53;
  vec3 shade=vec3(1.,.989,.89);
  if(flying){
    word=3;y=.062;h=.023;space=15.;weight=.8;
    if(!top && Time>12. && Time<14. && Dive<.5){word=7;y=.86;}
    shade+=min(Pulse,0.)*vec3(0.,.7,.7);
    h+=.004*abs(Pulse);
    c*=.47+.53*ramp(-.5,-.34,uv.y);
  }else{
    c*=.24+.76*ramp(.04,.295,.5-abs(uv.y));
    if(!top){
      bool bottom=uv.y>.393;
      word=bottom?(Mode==2.?4:2):(Mode==2.?6:1);
      y=bottom?.927:.853;
      h=bottom?.017:.026;
      weight=bottom?.88:.82;
      space=bottom?17.:19.;
      if(bottom)shade=vec3(1.,.789,.49);
    }
  }
  if(flying || !top)h*=TextScale;
  space=min(space,.92*14.*Width/(min(Width,Height)*h*float(Char(word,0))));
  float edge=Type(word,xy-Size*vec2(.5,y),h,space,weight);
  c=mix(c*(1.-.65*ramp(-2.5,0.,edge)),shade,saturate(edge+.5));
  if(Title){
    vec2 s=(xy-Size*vec2(.5,.115))/min(Width,Height)-vec2(.42,0.);
    s.x=abs(s.x);
    if(max(s.x,abs(s.y))<.024)
      c=(s.y>1.55*s.x-.008 && s.y<.014-1.55*s.x) || abs(s.y+.7*s.x-.004)<.0026?shade:Lacquer;
  }
  c+=.029*(fract(52.98*fract(dot(xy,vec2(.06711,.00584))))-.5);
  Pixel=vec4(c,1.);
}
