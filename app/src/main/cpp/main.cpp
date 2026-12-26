#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <ctime>
#include <cstdio>
#include "game.h"

static EGLDisplay dpy; static EGLSurface surf=EGL_NO_SURFACE; static EGLContext ctx;
static int W=1,H=1; static float UW=2400, camX=0;
static GLint uP,uS,uC,uM,uA,uCam,uUW,uR;
static Game g; static Input in; static int state=0, level=1;   // 0 menu, 1 main, 2 pause

static const char* VS=R"(#version 300 es
layout(location=0)in vec3 a; layout(location=1)in float l;
uniform vec3 p,s; uniform int m; uniform float asp,camx,uw; out float sh; out vec2 q;
void main(){
  q=a.xy*2.0; sh=l; vec3 w=a*s+p;
  if(m==1){sh=1.0; gl_Position=vec4(w.x/uw*2.0-1.0,1.0-w.y/1080.0*2.0,0,1);return;}
  vec3 e=w-vec3(camx,17,23); float c=0.819,n=0.574;
  float y=e.y*c-e.z*n, d=-e.y*n-e.z*c;
  gl_Position=vec4(e.x*2.4/asp,y*2.4,d*1.01-2.0,d);
})";
static const char* FS=R"(#version 300 es
precision mediump float; uniform vec4 col; uniform int rnd; in float sh; in vec2 q; out vec4 o;
void main(){ if(rnd==1&&dot(q,q)>1.0)discard; o=vec4(col.rgb*sh,col.a);} )";

static void draw(int mode,float x,float y,float z,float sx,float sy,float sz,unsigned c,float a=1,bool round=false){
  glUniform1i(uM,mode);glUniform1i(uR,round);glUniform3f(uP,x,y,z);glUniform3f(uS,sx,sy,sz);
  glUniform4f(uC,(c>>16&255)/255.f,(c>>8&255)/255.f,(c&255)/255.f,a);
  if(mode)glDrawArrays(GL_TRIANGLES,0,6); else glDrawArrays(GL_TRIANGLES,0,36);
}
static void box(float x,float y,float z,float sx,float sy,float sz,unsigned c){draw(0,x,y,z,sx,sy,sz,c);}
static void rect(float cx,float cy,float w,float h,unsigned c,float a=1,bool r=false){draw(1,cx,cy,0,w,h,1,c,a,r);}
static void text(const char*s,float cx,float cy,float px,unsigned c){
  static const int L[26]={025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,055655,044447,057755,
    065555,025552,065644,025563,065655,034216,072222,055557,055552,055775,055255,055222,071247};
  static const int D[10]={075557,026227,071747,071717,055711,074717,074757,071111,075757,075717};
  int n=0; while(s[n])n++;
  float x=cx-(n*4-1)*px/2;
  for(int i=0;i<n;i++,x+=4*px){
    char ch=s[i]; int bits=ch>='A'&&ch<='Z'?L[ch-'A']:ch>='0'&&ch<='9'?D[ch-'0']:ch=='-'?000700:ch==':'?002020:0;
    for(int r=0;r<5;r++)for(int k=0;k<3;k++)
      if(bits>>((4-r)*3+2-k)&1)rect(x+(k+.5f)*px,cy+(r-2)*px,px,px,c);
  }
}

struct Btn{float dx,dy,r;const char*label;unsigned col;};  // dari pojok kanan bawah
static const Btn BT[7]={{290,160,120,"OPER",0x6688dd},{450,310,110,"TEMBAK",0xcc66aa},{130,310,110,"LAMBUNG",0xdd6666},
  {290,470,110,"TEROBOS",0x55bb88},{500,115,85,"LARI",0x775533},{650,225,85,"GOCEK",0x775533},{490,515,85,"SATU-DUA",0x775533}};
static V joyC={260,790}, joy;

static void scene(){
  camX+=(std::clamp(g.b.x,-20.f,20.f)-camX)*.08f; glUniform1f(uCam,camX);
  glEnable(GL_DEPTH_TEST);
  box(0,-1,0,90,1,60,0x4f8a32); box(0,-.45f,0,64,.1f,39,0xc47a3d);
  for(float z:{-18.f,18.f})box(0,-.38f,z,60,.04f,.15f,0xffffff);
  for(float x:{-30.f,0.f,30.f})box(x,-.37f,0,.15f,.04f,36,0xffffff);
  for(int i=0;i<40;i++){float a=i*.157f;box(cosf(a)*5,-.36f,sinf(a)*5,.4f,.04f,.4f,0xffffff);}
  for(float x:{-30.f,30.f}){box(x,1.1f,-4,.3f,3,.3f,0xeeeeee);box(x,1.1f,4,.3f,3,.3f,0xeeeeee);box(x,2.6f,0,.3f,.3f,8.3f,0xeeeeee);}
  for(int i=-3;i<=3;i++){
    float x=i*12.f;
    box(x,1.5f,-26,6,4,4,0xddd5c0); box(x,4,-26,7,1,5,0xc0502a); box(x,.6f,-23.9f,1.2f,2.2f,.2f,0x2f6f70);
    box(x+6,1,-23,.6f,3,.6f,0x6b4423); box(x+6,3.5f,-23,3,2.5f,3,0x2e7d32);
  }
  for(float x=-32;x<=32;x+=2)box(x,.2f,-20.5f,.25f,1.4f,.25f,0xc9a85c);
  box(0,.5f,-20.5f,64,.15f,.1f,0xc9a85c);
  for(int i=0;i<24;i++){float x=-23+i*2.f;box(x,.4f,-21.8f,.8f,1.2f,.5f,i%3?0x3366cc:0xcc3333);box(x,1.3f,-21.8f,.5f,.5f,.5f,0xc68a5e);}
  for(int i=0;i<10;i++){
    Player&p=g.pl[i]; float x=p.p.x,z=p.p.z,sw=sinf(p.run)*(len(p.v)>.5f?.3f:0);
    unsigned shirt=i%5==0?(i?0xdd4477:0x22aacc):i<5?0xf5c518:0x8a35b0;
    box(x,-.35f,z,1,.02f,.8f,0x6b4020);
    if(i==g.sel){box(x,-.33f,z,1.5f,.02f,1.5f,0xffee33);box(x,3,z,.4f,.4f,.4f,0xffee33);}
    for(int s:{-1,1}){
      box(x+p.face.x*sw*s-p.face.z*.22f*s,.1f,z+p.face.z*sw*s+p.face.x*.22f*s,.3f,.9f,.3f,i<5?0x145a46:0xdddddd);
      box(x-p.face.z*.55f*s,1,z+p.face.x*.55f*s,.22f,.8f,.22f,0xc68a5e);
    }
    box(x,1,z,.75f,.95f,.6f,shirt); box(x,1.75f,z,.5f,.5f,.5f,0xc68a5e); box(x,2.05f,z,.55f,.18f,.55f,0x1a1010);
  }
  box(g.b.x,-.34f,g.b.z,.5f,.02f,.5f,0x6b4020);
  box(g.b.x,g.by,g.b.z,.5f,.5f,.5f,0xffffff); box(g.b.x,g.by+.26f,g.b.z,.22f,.03f,.22f,0x222222);
}
static void hud(){
  glDisable(GL_DEPTH_TEST); char s[48]; float m=UW/2;
  if(state==0){
    rect(m,540,UW,1080,0x103018,.75f);
    text("SEPAK BOLA KAMPUNG 3D",m,200,18,0xffd43b);
    text("TONJONG - CIGASONG",m,350,10,0xffffff);
    static const char*LV[3]={"MUDAH","SEDANG","SULIT"};
    const char*item[3]={"MAIN GAME",LV[level],"KELUAR"};
    for(int i=0;i<3;i++){rect(m,520+i*170,700,130,0x8a5a2b);text(item[i],m,520+i*170,12,0xffffff);}
    return;
  }
  rect(m-330,70,420,90,0xf5c518);text("KP TONJONG",m-330,70,8,0x2a1800);
  rect(m+330,70,420,90,0x8a35b0);text("KP CIGASONG",m+330,70,8,0xffffff);
  rect(m,70,220,100,0xfff3d6);snprintf(s,48,"%d - %d",g.score[0],g.score[1]);text(s,m,70,12,0x221100);
  int t=(int)ceilf(g.time);snprintf(s,48,"%d:%02d",t/60,t%60);text(s,m,165,8,0xffffff);
  rect(210,120,340,200,0x102010,.6f);
  for(int i=0;i<10;i++)rect(210+g.pl[i].p.x*5,120+g.pl[i].p.z*5,18,18,i==g.sel?0xffffff:i<5?0xf5c518:0xcc55ff,1,true);
  rect(210+g.b.x*5,120+g.b.z*5,10,10,0xff3333,1,true);
  snprintf(s,48,"PEMAIN %d",g.sel+1);text(s,UW-430,50,7,0xffd43b);
  rect(UW-430,100,300,18,0x222222);rect(UW-580+150*g.stamina,100,300*g.stamina,18,0x66ee88);
  if(g.charge>0)rect(m,230,500*g.charge,24,0xff7733);
  rect(UW-110,90,120,120,0x332211,.7f,true);text("II",UW-110,90,12,0xffffff);
  rect(joyC.x,joyC.z,330,330,0x332211,.5f,true);rect(joyC.x+joy.x*100,joyC.z+joy.z*100,140,140,0xffe0b0,.7f,true);
  for(const Btn&b:BT){rect(UW-b.dx,1080-b.dy,b.r*2,b.r*2,b.col,.65f,true);text(b.label,UW-b.dx,1080-b.dy,b.r*.065f,0xffffff);}
  if(g.msg>0)text("GOL",m,450,50,0xffee33);
  if(g.time<=0){text("SELESAI",m,450,30,0xffffff);text("TEKAN PAUSE",m,650,10,0xffffff);}
  if(state==2){rect(m,540,900,500,0x000000,.8f);text("LANJUT",m,430,18,0xffffff);text("MENU",m,650,18,0xffffff);}
}
static bool hit(V t,float x,float y,float r){return len(t-V{x,y})<r;}
static int32_t onInput(android_app*app,AInputEvent*e){
  if(AInputEvent_getType(e)!=AINPUT_EVENT_TYPE_MOTION)return 0;
  int a=AMotionEvent_getAction(e),act=a&AMOTION_EVENT_ACTION_MASK,idx=a>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
  bool down=act==AMOTION_EVENT_ACTION_DOWN||act==AMOTION_EVENT_ACTION_POINTER_DOWN;
  bool up=act==AMOTION_EVENT_ACTION_UP||act==AMOTION_EVENT_ACTION_POINTER_UP;
  float k=1080.f/H, m=UW/2;
  joy={}; in.sprint=in.shootHeld=false;
  for(size_t i=0;i<AMotionEvent_getPointerCount(e);i++){
    V t={AMotionEvent_getX(e,i)*k,AMotionEvent_getY(e,i)*k};
    bool fresh=down&&(int)i==idx;
    if(act==AMOTION_EVENT_ACTION_CANCEL||(up&&(act==AMOTION_EVENT_ACTION_UP||(int)i==idx)))continue;
    if(state==0){ if(!fresh)continue;
      if(hit(t,t.x,520,66)&&fabsf(t.x-m)<350){g.reset(level);state=1;}
      else if(fabsf(t.z-690)<66)level=(level+1)%3;
      else if(fabsf(t.z-860)<66)ANativeActivity_finish(app->activity);
    } else if(state==2){ if(fresh)state=t.z<540?1:0; }
    else if(fresh&&hit(t,UW-110,90,90))state=2;
    else if(t.x<UW*.4f){V d=(t-joyC)*(1/120.f);joy=len(d)>1?norm(d):d;}
    else for(int b=0;b<7;b++) if(hit(t,UW-BT[b].dx,1080-BT[b].dy,BT[b].r)){
      if(b==1)in.shootHeld=true; if(b==4)in.sprint=true;
      if(fresh){if(b==0)in.pass=true;if(b==2)in.lob=true;if(b==3)in.through=true;if(b==5)in.dribble=true;if(b==6)in.one2=true;}
    }
  }
  in.move=joy; return 1;
}
static void initGL(ANativeWindow*w){
  dpy=eglGetDisplay(EGL_DEFAULT_DISPLAY);eglInitialize(dpy,0,0);
  const EGLint at[]={EGL_RENDERABLE_TYPE,0x40,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,24,EGL_NONE};
  const EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
  EGLConfig c;EGLint n;eglChooseConfig(dpy,at,&c,1,&n);
  surf=eglCreateWindowSurface(dpy,c,w,0);ctx=eglCreateContext(dpy,c,0,ca);eglMakeCurrent(dpy,surf,surf,ctx);
  GLuint pr=glCreateProgram();
  for(int i=0;i<2;i++){GLuint sh=glCreateShader(i?GL_FRAGMENT_SHADER:GL_VERTEX_SHADER);const char*src=i?FS:VS;
    glShaderSource(sh,1,&src,0);glCompileShader(sh);glAttachShader(pr,sh);}
  glLinkProgram(pr);glUseProgram(pr);
  auto U=[&](const char*s){return glGetUniformLocation(pr,s);};
  uP=U("p");uS=U("s");uC=U("col");uM=U("m");uA=U("asp");uCam=U("camx");uUW=U("uw");uR=U("rnd");
  // kubus: 6 sisi, x y z terang. Sisi pertama (depan) juga dipakai sebagai kotak 2D
  static float v[36*4];int o=0;const int axis[6]={2,1,0,0,1,2},sg[6]={1,1,1,-1,-1,-1};
  const float light[6]={.82f,1,.7f,.6f,.4f,.5f},q[6][2]={{-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1}};
  for(int f=0;f<6;f++)for(int i=0;i<6;i++){float p[3];int ax=axis[f];p[ax]=.5f*sg[f];
    p[(ax+1)%3]=.5f*q[i][0];p[(ax+2)%3]=.5f*q[i][1];
    for(int j=0;j<3;j++)v[o++]=p[j];v[o++]=light[f];}
  GLuint vb;glGenBuffers(1,&vb);glBindBuffer(GL_ARRAY_BUFFER,vb);glBufferData(GL_ARRAY_BUFFER,sizeof v,v,GL_STATIC_DRAW);
  glVertexAttribPointer(0,3,GL_FLOAT,0,16,0);glVertexAttribPointer(1,1,GL_FLOAT,0,16,(void*)12);
  glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);
  glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
}
static void onCmd(android_app*app,int32_t cmd){
  if(cmd==APP_CMD_INIT_WINDOW&&app->window)initGL(app->window);
  if(cmd==APP_CMD_TERM_WINDOW&&surf!=EGL_NO_SURFACE){
    eglMakeCurrent(dpy,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(dpy,ctx);eglDestroySurface(dpy,surf);eglTerminate(dpy);surf=EGL_NO_SURFACE;
    if(state==1)state=2;
  }
}
static double now(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
void android_main(android_app*app){
  app->onAppCmd=onCmd;app->onInputEvent=onInput;g.reset(1);double last=now();
  while(!app->destroyRequested){
    int ev;android_poll_source*src;
    while(ALooper_pollOnce(surf==EGL_NO_SURFACE?-1:0,0,&ev,(void**)&src)>=0){
      if(src)src->process(app,src);
      if(app->destroyRequested)return;
    }
    if(surf==EGL_NO_SURFACE)continue;
    double t=now();float dt=std::min(.033,t-last);last=t;
    if(state==1){g.update(in,dt);in.pass=in.lob=in.through=in.dribble=in.one2=false;}
    eglQuerySurface(dpy,surf,EGL_WIDTH,&W);eglQuerySurface(dpy,surf,EGL_HEIGHT,&H);
    glViewport(0,0,W,H);UW=1080.f*W/H;glUniform1f(uA,(float)W/H);glUniform1f(uUW,UW);
    glClearColor(.35f,.6f,.3f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    scene();hud();eglSwapBuffers(dpy,surf);
  }
}
