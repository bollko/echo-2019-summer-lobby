// Runs an original 2019 script DLL in today's Echo VR. Installed as scripts\<id>.dll; loads scripts\y2019\<id>.dll.
// Offsets are for echovr.exe build 631547.
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <cmath>
#include <unordered_map>
#include <map>
#include <set>
#include <intrin.h>
typedef uint64_t u64; typedef u64 (*F)(...);
static u64 O[0x40], *T; static HMODULE self; static wchar_t logp[MAX_PATH]; static volatile LONG lines;
static void say(const char* f,...){ if(InterlockedIncrement(&lines)>400) return; FILE* h=_wfopen(logp,L"a"); if(!h) return; va_list a; va_start(a,f); vfprintf(h,f,a); va_end(a); fputc('\n',h); fclose(h); }
static u64 quiet1(const char*){ say("script message (60)"); return 0; }
static u64 quiet2(){ say("script message (68)"); return 0; }
static u64 quiet3(){ say("script message (70)"); return 0; }
// persistent call record: 0xd0 bytes in 2019, 0xe0 today
static void up(const char* s,char* d){ memcpy(d,s,0x50); memcpy(d+0x58,s+0x50,0x60); memcpy(d+0xb8,s+0xb0,8); memcpy(d+0xc0,s+0xb0,8); memcpy(d+0xc8,s+0xb8,0x18); }
static void down(const char* s,char* d){ memcpy(d,s,0x50); memcpy(d+0x50,s+0x58,0x60); memcpy(d+0xb0,s+0xb8,8); memcpy(d+0xb8,s+0xc8,0x18); }
// The game keeps the record's address between calls, so every 2019 record has one lasting copy in today's layout.
struct Copy{ alignas(16) char n[0xe0]; char seen[0xe0]; };
static std::unordered_map<char*,Copy*> copies; static SRWLOCK lock=SRWLOCK_INIT;
static Copy* lasting(char* f){
    AcquireSRWLockExclusive(&lock); Copy*& c=copies[f]; if(!c){ c=(Copy*)_aligned_malloc(sizeof(Copy),16); memset(c,0,sizeof(Copy)); } Copy* k=c; ReleaseSRWLockExclusive(&lock);
    if(*(u64*)k->n&&memcmp(k->n,k->seen,0xe0)){ int o=0; while(k->n[o]==k->seen[o]) o++; say("game changed record +%x between calls",o); }
    up(f,k->n); return k; }
static void back(Copy* k,char* f){ down(k->n,f); memcpy(k->seen,k->n,0xe0); }
// A fault inside a game function called for a 2019 script is logged and that script object is parked, instead of taking the game down.
static u64 parked[64]; static volatile LONG nparked; static bool isparked(u64 s){ for(LONG i=0;i<nparked&&i<64;i++) if(parked[i]==s) return true; return false; }
static int fault(EXCEPTION_POINTERS* e,u64 script,const char* what){ if(e->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    LONG i=InterlockedIncrement(&nparked)-1; if(i<64) parked[i]=script; say("FAULT in %s at echovr+%llx, script object parked",what,(u64)e->ExceptionRecord->ExceptionAddress-(u64)GetModuleHandleW(0)); return EXCEPTION_EXECUTE_HANDLER; }
static u64 guarded(F real,u64 a,u64 b,u64 c,u64 d,const char* what){ u64 s=*(u64*)a; __try{ return real(a,b,c,d); } __except(fault(GetExceptionInformation(),s,what)){ return 0; } }
static volatile LONG alarm; static F movenode; static volatile LONG moves;
static bool early; static u64 node(char* f,F real){ if(isparked(*(u64*)f)) return 0; if(early&&*(uint32_t*)(f+0x10)==0xd60ce73b) return 0;      // the anemone's colour is drawn before it is first shown: 2019's server had done it long before
    Copy* k=lasting(f); u64 r=guarded(real,(u64)k->n,0,0,0,"node"); back(k,f); if(real==movenode&&InterlockedIncrement(&moves)<=24) say("move step %x result %lld",*(uint32_t*)(f+0x10),(long long)r); return r; }      // 0 = still waiting
// Questions are asked for a parked script too: an unanswered one leaves junk in the buffer (a list of 841 million = the freeze of 31 Dec 16:05).
// "Is it held": today's game asks for the actor as type 7 (a whole reference, 24 bytes); 2019's scripts only answer type 2 (the id), so it always got "invalid actor".
static u64 heldreal; static thread_local u64 heldask; static u64 heldwrap(u64 in,u64 name,u64 type,u64* out){ if((int)type!=7) return ((F)heldask)(in,name,type,out); u64 id=~0ull; ((F)heldask)(in,name,(u64)2,&id); out[0]=~0ull; out[1]=0x0000ffffffffffffull; out[2]=id; return 0; }
static u64 query(char* f,u64 buf,u64 in,u64 ask,F real){ if(heldreal&&(u64)real==heldreal){ heldask=ask; ask=(u64)&heldwrap; } Copy* k=lasting(f); LONG was=nparked; u64 r=guarded(real,(u64)k->n,buf,in,ask,"query"); if(nparked!=was) memset((void*)buf,0,0x20); back(k,f); return r; }   // buffer style: the record is the first argument
static void forget(char* script){ AcquireSRWLockExclusive(&lock); for(auto i=copies.begin();i!=copies.end();) if(*(char**)i->second->n==script){ _aligned_free(i->second); i=copies.erase(i); } else ++i; ReleaseSRWLockExclusive(&lock); }
static unsigned char *code; static size_t used; static struct{u64 real; void* t;} known[512]; static int nk;
static void* wrap(u64 real){          // mov rdx,real / mov rax,node / jmp rax
    for(int i=0;i<nk;i++) if(known[i].real==real) return known[i].t;
    if(!code) code=(unsigned char*)VirtualAlloc(0,65536,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);
    if(!code||nk==512) return 0;
    unsigned char* p=code+used; used+=32; p[0]=0x48;p[1]=0xba; memcpy(p+2,&real,8); p[10]=0x48;p[11]=0xb8; u64 n=(u64)&node; memcpy(p+12,&n,8); p[20]=0xff;p[21]=0xe0; known[nk].real=real; known[nk++].t=p; return p; }
#include "actor7.h"
// today's actor reference: no handle yet (-1, ffffffff 0000ffff), then the id. Same bytes as today's scripts write for "find by id".
struct Ref{u64 a; uint32_t b,c; u64 id;}; static Ref refs[8192]; static volatile LONG refn;      // read later through its address: must outlive this call
static u64 set7(u64 params,u64 off,u64* v,F real){ Ref* r=&refs[(ULONG)InterlockedIncrement(&refn)%8192]; *r={~0ull,0xffffffffu,0xffffu,*v}; return real(params,off,r,(u64)0); }
static void* jump9(u64 real,u64 f){ if(!wrap(real)) return 0; unsigned char* p=code+used; used+=32; p[0]=0x49;p[1]=0xb9; memcpy(p+2,&real,8); p[10]=0x48;p[11]=0xb8; memcpy(p+12,&f,8); p[20]=0xff;p[21]=0xe0; return p; }     // mov r9,real / jmp f
static void* wrap7(u64 real){ static struct{u64 r; void* t;} k[256]; static int n; for(int i=0;i<n;i++) if(k[i].r==real) return k[i].t;
    void* p=n<256?jump9(real,(u64)&set7):0; if(p){ k[n].r=real; k[n++].t=p; } return p; }
// Systems that today's game no longer has, or whose 2019 answer came from the server. Nothing here is ever sent online.
static const u64 SETFLAG=0x9c83eed93a09a0d5,FLAG=0x85ce4f2fe5b6b583,SENDEVENT=0xc1f6e51f965814b5,FILTER=0x5b590bcf8ae295ed,PEER=0x85ce4f2ff3bfb196,SENSOR=0xdc6c338338e69dae,NETGAME=0x993e022a8336e85a;
static const u64 HELDX=0x7b10ade0f7889ec2,GRABPART=0x2e40131422f7b1fc;
static u64 zero(){ return 0; } static u64 base;
static std::map<std::pair<u64,u64>,bool> flags; static std::set<char*> begun; static SRWLOCK flock=SRWLOCK_INIT;     // net flags, kept per script object on this PC
static thread_local u64 fname; static thread_local bool fvalue;
static u64 setname(u64,u64,u64* v){ fname=*v; return 0; }
static u64 setvalue(u64,u64,unsigned char* v){ fvalue=*v!=0; return 0; }
static bool first(char* f){ AcquireSRWLockExclusive(&flock); bool n=begun.insert(f).second; if(!n) begun.erase(f); ReleaseSRWLockExclusive(&flock); return n; }     // node protocol: first call prepares (-1), second does the work (0)
static u64 skipnode(char* f){ return first(f)?~0ull:0; }
static u64 flagnode(char* f){ if(first(f)) return ~0ull; AcquireSRWLockExclusive(&flock); bool& b=flags[{*(u64*)f,fname}]; bool was=b; b=fvalue; ReleaseSRWLockExclusive(&flock); if(was!=fvalue&&fvalue) alarm=1; if(was!=fvalue) say("flag %llx = %d",fname,(int)fvalue); return 0; }
static u64 flagask(char* f,u64* buf,u64* in){ AcquireSRWLockShared(&flock); auto i=flags.find({*(u64*)f,in[4]}); *buf=i!=flags.end()&&i->second; ReleaseSRWLockShared(&flock); return 0; }
static const u64 SETREAL=0x9c83eed92e00a0de,REAL=0x85ce4f2ff1bfb588,SETSYM=0x23a7b24137e6c53e,SYM=0x5d23ac8ea76ce204,ISSERVER=0x0a5d675babbe8171;
static std::map<std::pair<u64,u64>,u64> vals; static thread_local u64 vvalue;      // net numbers and names, kept per script object on this PC like the flags
static u64 setreal(u64,u64,uint32_t* v){ vvalue=*v; return 0; }
static u64 setsym(u64,u64,u64* v){ vvalue=*v; return 0; }
static u64 valnode(char* f){ if(first(f)) return ~0ull; AcquireSRWLockExclusive(&flock); vals[{*(u64*)f,fname}]=vvalue; ReleaseSRWLockExclusive(&flock); return 0; }
template<int N> static u64 valask(char* f,u64* buf,u64* in){ AcquireSRWLockShared(&flock); auto i=vals.find({*(u64*)f,in[N]}); *buf=i!=vals.end()?i->second:0; ReleaseSRWLockShared(&flock); return 0; }
static u64 realget(u64* buf,u64,uint32_t* out){ *out=(uint32_t)*buf; return 0; }
static u64 symget(u64* buf,u64,u64* out){ *out=*buf; return 0; }
static u64 flagget(u64* buf,u64,unsigned char* out){ *out=*buf!=0; return 0; }
#include "sensors.h"
// Today's server never answers these sensors, so this PC tests its own player's head against the 2019 box.
// ponytail: local player only, 0.5 m allowance for body and hands; other players need the game's player list
static bool head(float* p){ __try{ u64 exe=(u64)GetModuleHandleW(0),r=*(u64*)(exe+0x20a0470),n=r?*(u64*)(r+0x2ce80):0; if(!n) return false; alignas(16) float o[8]={}; ((void(*)(u64,float*))(exe+0x629c30))(n,o); p[0]=o[4]; p[1]=o[5]; p[2]=o[6]; return p[0]==p[0]; } __except(EXCEPTION_EXECUTE_HANDLER){ return false; } }
static bool inbox(const float* b,const float* p){ float v[3]={p[0]-b[0],p[1]-b[1],p[2]-b[2]},x=-b[3],y=-b[4],z=-b[5],w=b[6];      // v turned back by the box's rotation
    float t[3]={2*(y*v[2]-z*v[1]),2*(z*v[0]-x*v[2]),2*(x*v[1]-y*v[0])}; float q[3]={v[0]+w*t[0]+y*t[2]-z*t[1],v[1]+w*t[1]+z*t[0]-x*t[2],v[2]+w*t[2]+x*t[1]-y*t[0]};
    for(int i=0;i<3;i++) if(fabsf(q[i])>b[7+i]/2+0.5f) return false; return true; }
static float testhead[3]; static bool testing;
static u64 sensorask(char*,u64* buf,u64* in){ *buf=0; float p[3]; if(testing) memcpy(p,testhead,12); else if(!head(p)){ static bool s; if(!s){ s=true; say("no head position"); } return 0; }
    static bool told; if(!told){ told=true; say("head at %.2f %.2f %.2f",p[0],p[1],p[2]); }
    for(auto& s:SENSORS) if(s.actor==in[2]){ *buf=inbox(s.f,p); return 0; } static bool m; if(!m){ m=true; say("unknown sensor actor %llx",in[2]); } return 0; }
static u64 sensorget(u64* buf,u64,int* out){ *out=(int)*buf; return 0; }
extern "C" __declspec(dllexport) void shim_head(float x,float y,float z){ testing=true; testhead[0]=x; testhead[1]=y; testhead[2]=z; }
// Touch objects: 2019's touch system said who holds or presses them. Here: this player's hands inside the object's 2019 sphere.
// The other players' hands: others.h
static const u64 HOLD=0x5b0cfcd162457df4,HOLDERS=0x6c008b1181cd3592,GRAB=0x271f62873e5d67b4,PRESS=0x8df3fc8374e0dd5c;
struct Kind{ const wchar_t* id; uint32_t handler,touch,self; u64 event; };      // handler rva, places of the touch actor and own actor in the script's data
static const Kind KINDS[]={{L"34235a9e4a85a350",0x83f0,0x58,0x58,GRAB},{L"29fdd140b76233bb",0x70f0,0x80,0x98,GRAB},{L"0f9dd162ba384513",0xd730,0xb0,0xc8,PRESS},{L"1a8d43ee65fcc902",0,0x08,0x08,0}};
static const Kind* touch; static bool pearl; static float testhand[2][3]; static bool testinghands;
#include "touch.h"
struct Held{ int n; const float* spot; u64 sent; int own,others; };      // n = own + other players' hands
 static std::unordered_map<u64,Held> held;
// the play space's own place: the pose call used for the head adds the head's place in the room
static bool hands(float w[2][3]){ if(testinghands){ memcpy(w,testhand,24); return true; } __try{ u64 exe=(u64)GetModuleHandleW(0); if(!*(u64*)(exe+0x20c77a0)||!*(uint32_t*)(exe+0x20223cc)) return false;
    u64 rr=*(u64*)(exe+0x20a0470),n=rr?*(u64*)(rr+0x2ce80):0; if(!n) return false; alignas(16) float o[8]; memcpy(o,(void*)(*(u64*)(*(u64*)(n+0x70)+0x28)+*(uint16_t*)(n+0x78)*0x30ull),32); static const u64 get[2]={0x72c780,0x72df40};
    for(int h=0;h<2;h++){ alignas(16) float v[4]={}; ((float*(*)(float*,int))(exe+get[h]))(v,1); float t[3]={2*(o[1]*v[2]-o[2]*v[1]),2*(o[2]*v[0]-o[0]*v[2]),2*(o[0]*v[1]-o[1]*v[0])};
        w[h][0]=o[4]+v[0]+o[3]*t[0]+o[1]*t[2]-o[2]*t[1]; w[h][1]=o[5]+v[1]+o[3]*t[1]+o[2]*t[0]-o[0]*t[2]; w[h][2]=o[6]+v[2]+o[3]*t[2]+o[0]*t[1]-o[1]*t[0]; } return true; } __except(EXCEPTION_EXECUTE_HANDLER){ return false; } }
static float reach(const float* c,int* n){ float w[2][3],best=1e9f; *n=0; if(!hands(w)){ static bool m; if(!m){ m=true; say("no hand positions"); } return best; }
    for(auto& p:w){ float x=p[0]-c[0],y=p[1]-c[1],z=p[2]-c[2],d=sqrtf(x*x+y*y+z*z); if(d<best) best=d; *n+=d<c[3]+(pearl?0.f:0.1f); } return best; }
static Held& heldof(u64 s){ AcquireSRWLockExclusive(&flock); Held& h=held[s]; ReleaseSRWLockExclusive(&flock); return h; }      // entries stay in place when the table grows
static int holding(char* f){ return heldof(*(u64*)f).n; }
static u64 holdask(char* f,u64* buf,u64*){ *buf=holding(f); return 0; }
static u64 heldget(u64* buf,u64,unsigned char* out){ *out=*buf!=0; return 0; }
static u64 countget(u64* buf,u64,int* out){ *out=*buf>1?3:(int)*buf; return 0; }      // 2019 wanted three holders for a full charge; alone, both hands do it
extern "C" __declspec(dllexport) void shim_hands(float* w){ testinghands=true; memcpy(testhand,w,24); }
static u64 peerask(){ return 0; }
static u64 peerget(u64,u64,u64* out){ *out=0; return 0; }
// Script 5442ec552f4ac964 (chests + fish): these two checks start the loops that notice nearby players. The 2019 server ran them; each PC runs them now.
static bool chest;
static u64 isserver(u64 buf,u64 off,unsigned char* out,F real){ if(touch&&!pearl){ u64 at=(u64)_ReturnAddress()-base; *out=(at>=0x12140&&at<0x121cb)||(at>=0x11cb0&&at<0x11d3b); return 0; } u64 at=(u64)_ReturnAddress()-base; if(chest&&((at>=0x14c80&&at<0x14d20)||(at>=0x187e0&&at<0x18880))){ *out=1; return 0; } return real(buf,off,out,(u64)0); }
// fish diagnosis: what the chest script is told about speed and places, first values quiet and first values with a player near (remove when the fish swim)
static int left[2][4]={{8,12,12,12},{16,24,24,24}}; 
template<int K> static u64 peek(u64 buf,u64 off,float* out,F real){ u64 r=real(buf,off,out,(u64)0); int a=alarm!=0; if(left[a][K]>0){ left[a][K]--; say("%s %s %.4f from %llx",a?"near":"quiet",K==0?"setting":K==1?"x":K==2?"y":"z",*out,(u64)_ReturnAddress()-base); } return r; }
// 2019 sent these events to every player and back to the sender; here they reach only this object, on this PC.
static thread_local u64 evname; static u64 setevent(u64,u64,u64* v){ evname=*v; return 0; }
static void tell(char* s,u64 event,uint32_t from,u64 comp){ u64* g=*(u64**)(s+0x68); if(!g||!touch->handler) return; u64* a=g+from/8; u64 ev[7]={event,a[0],a[1],a[2],a[2],comp,~0ull}; ((F)(base+touch->handler))(s,ev); }
static u64 sendnode(char* f){ if(first(f)) return ~0ull; if(*(uint32_t*)(f+0x10)==0x50dadf00&&!holding(f)) return 0;      // 'still touched' of the anemone: 2019 measured to the hand's actor, which is not known here
    static volatile LONG n; if(InterlockedIncrement(&n)<=30) say("event %llx",evname); tell(*(char**)f,evname,touch->self,~0ull); return 0; }
static u64 yesserver(char* f){ return first(f)?~0ull:*(uint32_t*)(f+0x10)==0x9a04d4e2?0:1; }      // 0 = server's way on, 1 = player's; only the anemone's random colour is server work
static bool gone(u64 s){ if(touch&&(s==HOLD||s==HOLDERS||s==SETREAL||s==REAL||s==SETSYM||s==SYM||s==ISSERVER)) return true; return s==SENSOR||s==SETFLAG||s==FLAG||s==SENDEVENT||s==FILTER||s==PEER; }
static u64 reg(u64 sys,const char* name,uint32_t type,uint32_t* off,u64* set){
    if(gone(sys)){ *off=0; *set=(sys==SETFLAG||sys==SETREAL||sys==SETSYM)&&!strcmp(name,"name")?(u64)&setname:sys==SETREAL&&!strcmp(name,"value")?(u64)&setreal:sys==SETSYM&&!strcmp(name,"value")?(u64)&setsym:sys==SENDEVENT&&!strcmp(name,"name")?(u64)&setevent:sys==SETFLAG&&!strcmp(name,"value")?(u64)&setvalue:(u64)&zero; return 1; }
    if(type==2) for(auto& a:A7) if(a.sys==sys&&!strcmp(a.name,name)){ u64 r=((F)T[2])(sys,name,(u64)7,off,set); if(*set) *set=(u64)wrap7(*set); return r; }
    return ((F)T[2])(sys,name,(u64)type,off,set); }
static u64 regget(u64 sys,const char* name,uint32_t type,uint32_t* off,u64* get){
    if(gone(sys)){ *off=0; *get=sys==HOLD?(!strcmp(name,"held")?(u64)&heldget:(u64)&zero):sys==HOLDERS?(!strcmp(name,"holderscount")?(u64)&countget:(u64)&zero):sys==SENSOR?(u64)&sensorget:sys==FLAG?(u64)&flagget:sys==REAL?(u64)&realget:sys==SYM?(u64)&symget:(u64)&peerget; return 1; }
    u64 r=((F)T[3])(sys,name,(u64)type,off,get); if(sys==NETGAME&&!strcmp(name,"isserver")&&*get) *get=(u64)jump9(*get,(u64)&isserver);
    if(chest&&*get){ if(sys==0xb6902a1ae8c3d7f8) *get=(u64)jump9(*get,(u64)&peek<0>); else if(sys==0x911617dc6f190bd2&&!strncmp(name,"position.",9)) *get=(u64)jump9(*get,name[9]=='x'?(u64)&peek<1>:name[9]=='y'?(u64)&peek<2>:(u64)&peek<3>); }
    return r; }
static void* look(u64 h){ if(h==SETFLAG) return (void*)&flagnode; if(touch){ if(h==SETREAL||h==SETSYM) return (void*)&valnode; if(h==ISSERVER) return (void*)&yesserver; if(h==SENDEVENT&&!pearl) return (void*)&sendnode; } if(gone(h)) return (void*)&skipnode; u64 r=((F)T[0])(h); if(h==0x8491790443eabe13) movenode=(F)r; return r?wrap(r):0; }
static void* look1(u64 h){          // sub rsp,38h / mov rax,real / mov [rsp+20h],rax / mov rax,query / call rax / add rsp,38h / ret
    if(touch){ if(h==HOLD||h==HOLDERS) return (void*)&holdask; if(h==REAL) return (void*)&valask<4>; if(h==SYM) return (void*)&valask<5>; } if(h==FLAG) return (void*)&flagask; if(h==PEER) return (void*)&peerask; if(h==SENSOR) return (void*)&sensorask; u64 r=((F)T[1])(h); if(!r) return 0; if(h==HELDX) heldreal=r; static struct{u64 r; void* t;} k[256]; static int n; for(int i=0;i<n;i++) if(k[i].r==r) return k[i].t;
    if(n==256||!wrap(r)) return 0; unsigned char* p=code+used; used+=48; u64 q=(u64)&query; unsigned char c[]={0x48,0x83,0xec,0x38,0x48,0xb8,0,0,0,0,0,0,0,0,0x48,0x89,0x44,0x24,0x20,0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xd0,0x48,0x83,0xc4,0x38,0xc3};
    memcpy(c+6,&r,8); memcpy(c+21,&q,8); memcpy(p,c,sizeof c); k[n].r=r; k[n++].t=p; return p; }
#define S(n,a) ((F)O[a/8])
static u64 c80(u64 a,u64 b,u64 c,u64 d,u64,u64 name){ return S(0,0x90)(a,b,c,d,name); }      // level settings: the name hash is the 5th argument in 2019, the 6th today
static u64 c88(u64 h){ return S(0,0x98)((u64)0,h); }
static u64 cb0(u64 a,u64 b,u64 c,u64 d){ return S(0,0xa8)((u64)0,a,b,c,d); }
static u64 cb8(u64 a,u64 b,u64 c,u64 d,u64 e,u64 f,u64 g,u64 h,u64 i){ S(0,0xb0)(a,b,c,d,e,f,g,h,i); return 1; }
static u64 c50(char* s){ u64 r=S(0,0x50)(s); forget(s); for(LONG i=0;i<nparked&&i<64;i++) if(parked[i]==(u64)s) parked[i]=0;      // the next object may get the same address
    AcquireSRWLockExclusive(&flock); for(auto i=flags.begin();i!=flags.end();) i=i->first.first==(u64)s?flags.erase(i):std::next(i); for(auto i=vals.begin();i!=vals.end();) i=i->first.first==(u64)s?vals.erase(i):std::next(i); held.erase((u64)s); ReleaseSRWLockExclusive(&flock); return r; }
// Sharks: 2019's three fins stood still in the water. Own addition: they swim round the circle they stood on, nose first (the tips sweep back).
#include "sharks.h"
struct Param{ uint32_t off; u64 set; }; static Param param(u64 sys,const char* name,uint32_t type){ Param p={}; ((F)T[2])(sys,name,(u64)type,&p.off,&p.set); return p; }
static bool nosharks; static int sharkfault(EXCEPTION_POINTERS* e){ if(e->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH; nosharks=true; say("FAULT in shark step at echovr+%llx, sharks off",(u64)e->ExceptionRecord->ExceptionAddress-(u64)GetModuleHandleW(0)); return EXCEPTION_EXECUTE_HANDLER; }
static u64 sharkstep(F real,char* k){ __try{ return real((u64)k,(u64)0,(u64)0,(u64)0); } __except(sharkfault(GetExceptionInformation())){ return 0; } }      // a fault here stops only the sharks, never the pearl
static void run(char* s,u64 sys,int slot,u64 actor,const float* v,int nv,const char* const* names,int mode){      // one of today's own steps: prepare, hand over the values, do it
    struct Step{ F real; Param actor,transform,space,mode,v[4]; }; static Step st[2]; Step& q=st[mode!=0]; alignas(16) static char rec[6][0xe0],block[6][0x400]; char* k=rec[slot];      // block: the step's values; steptest.py: today's steps write 0x60 of it
    if(!q.real){ u64 r=((F)T[0])(sys); if(!r) return; q.actor=param(sys,"actor",7); q.transform=param(sys,"transform",2); q.space=param(sys,"space",0); if(mode) q.mode=param(sys,"mode",0); for(int i=0;i<nv;i++) q.v[i]=param(sys,names[i],1); q.real=(F)r; }
    memset(k,0,0xe0); *(u64*)k=(u64)s; *(u64*)(k+0x10)=0x5a4a0000u+slot; *(u64*)(k+0x48)=~0ull; memset(block[slot],0,0x400); *(u64*)(k+0xb0)=(u64)block[slot]; *(u64*)(k+0x20)=*(u64*)(k+0x28)=*(u64*)(k+0x30)=*(u64*)(s+0x58);
    static Ref who[6]; static const u64 root=0xabfe651c8d260515; static const int world=2; who[slot]={~0ull,0xffffffffu,0xffffu,actor};
    if((long long)sharkstep(q.real,k)>=0){ if(!nosharks){ nosharks=true; say("shark step not prepared"); } return; }
    u64 p=(u64)block[slot]; if(nosharks) return; F a=(F)q.actor.set; if(!a) return;
    a(p,(u64)q.actor.off,&who[slot],(u64)0); ((F)q.transform.set)(p,(u64)q.transform.off,&root,(u64)0); ((F)q.space.set)(p,(u64)q.space.off,&world,(u64)0); if(mode) ((F)q.mode.set)(p,(u64)q.mode.off,&mode,(u64)0);
    for(int i=0;i<nv;i++) ((F)q.v[i].set)(p,(u64)q.v[i].off,&v[i],(u64)0);
    u64 r=sharkstep(q.real,k); static int told; if(told<8){ told++; say("shark step %d result %lld",slot,(long long)r); } }
static void sharks(char* s){ static const char* const pn[]={"position.x","position.y","position.z"},*const rn[]={"rotation.x","rotation.y","rotation.z","rotation.w"};
    double t=*(u64*)(s+0x58)/1e6; for(int i=0;i<3;i++){ float a=(float)fmod(SHARKS[i].at-0.35*t,6.283185307179586),h=(1.5707963f-a)/2;      // 0.35 rad/s = about 0.5 m/s
        float p[3]={SHARK_X+SHARK_R*cosf(a),SHARK_Y,SHARK_Z+SHARK_R*sinf(a)},q[4]={0,sinf(h),0,cosf(h)};
        run(s,0x8491790443eabe13,2*i,SHARKS[i].actor,p,3,pn,0); run(s,0xd31c337775f5a85f,2*i+1,SHARKS[i].actor,q,4,rn,2); } }
// Real grab: today's own 'is it held' question (left hand, right hand) about the object's 2019 grab actor (level/grabs.py). Asked only with a hand close by.
static volatile LONG grabseen;
static u64 heldanswer(u64* in,u64 name,uint32_t type,u64* out){ if((int)type==7&&name==0xe32dc7dbda9b4ba2){ out[0]=~0ull; out[1]=0x0000ffffffffffffull; out[2]=in[2]; } else if((int)type==2){ if(name==0xe32dc7dbda9b4ba2) *out=in[2]; else if(name==0xba12176650c3ed56) *out=in[3]; } return 0; }
static int realgrab(char* s,u64 actor){
    struct Get{ uint32_t off; u64 f; }; static F ask; static Get side[2]; static int state;
    if(!state){ ask=(F)((F)T[1])(HELDX); if(ask){ ((F)T[3])(HELDX,"left",(u64)4,&side[0].off,&side[0].f); ((F)T[3])(HELDX,"right",(u64)4,&side[1].off,&side[1].f); } state=ask&&side[0].f&&side[1].f?1:2; if(state==2) say("no 'held' question in this game"); }
    if(state==2) return 0;
    alignas(16) char rec[0xe0]={},buf[0x340]={}; *(u64*)rec=(u64)s; *(u64*)(rec+0x10)=0x5a4a0100; *(u64*)(rec+0x48)=~0ull; *(u64*)(rec+0x20)=*(u64*)(rec+0x28)=*(u64*)(rec+0x30)=*(u64*)(s+0x58);
    u64 in[4]={(u64)rec,0,actor,GRABPART}; int n=0;
    __try{ ask((u64)rec,(u64)buf,(u64)in,(u64)&heldanswer); for(auto& g:side){ unsigned char v[8]={}; ((F)g.f)((u64)buf,(u64)g.off,v,(u64)0); n+=v[0]!=0; } }
    __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){ state=2; say("FAULT in 'held' question, back to touch"); return 0; }
    if(n&&!InterlockedExchange(&grabseen,1)) say("first real grab, actor %llx",actor); return n; }
// per frame: a new touch sends the event 2019's touch system sent, through the script's own handler
#include "others.h"
static bool grabkind; static u64 g0(char* s){ return (*(u64**)(s+0x68))[touch->touch/8+2]; }
// one grab = one event, whether the question above or the game's own event says it first
static void grabbed(char* s,Held& h){ u64 t=*(u64*)(s+0x58); if(h.sent&&t-h.sent<250000) return; h.sent=t; static volatile LONG n; if(!pearl&&InterlockedIncrement(&n)<=40) say("grab sent to the script"); tell(s,touch->event,touch->touch,0xd669c4681ba186d0); }
static u64 onevent(char* s,u64* ev,u64 c,u64 d){ if(isparked((u64)s)) return 0; u64* g=*(u64**)(s+0x68); if(ev&&ev[0]==PRESS&&g){ bool mine=ev[4]==g0(s); static volatile LONG n; if(InterlockedIncrement(&n)<=20) say("game says hand attached to %llx%s",ev[4],mine?", ours":""); if(mine) grabbed(s,heldof((u64)s)); } return ((F)O[0x160/8])(s,ev,c,d); }
static u64 touchtick(char* s){ if(pearl&&!nosharks) sharks(s); Held& h=heldof((u64)s); u64* g=*(u64**)(s+0x68);
    if(!h.spot&&g){ u64 id=g[touch->touch/8+2]; static const float none[4]={0,0,0,-1}; h.spot=none; for(auto& t:TOUCH) if(!wcscmp(t.id,touch->id)&&(!t.actor||t.actor==id)) h.spot=t.c; if(h.spot==none) say("no place for touch actor %llx",id); }
    if(h.spot){ int was=h.n,own=h.own,oth=h.others; float d=reach(h.spot,&h.own); if(grabkind) h.own=d<0.8f||own?realgrab(s,g0(s)):0;
        h.others=otherson(s,h.spot,pearl?0.f:0.1f,grabkind); h.n=h.own+h.others; if(h.others>oth) say("another player's hand at %.2f %.2f %.2f",h.spot[0],h.spot[1],h.spot[2]);
        if((h.n>0)!=(was>0)||(h.n!=was&&pearl)) say("hands %d at %.2f %.2f %.2f, distance %.2f",h.n,h.spot[0],h.spot[1],h.spot[2],d);
        static float close=1.f; if(d<close-0.1f){ close=d; say("nearest hand so far %.2f",d); }
        if((grabkind?(h.own&&!own)||h.others>oth:h.n&&!was)&&touch->event) grabbed(s,h); }
    if(!early||!g) return ((F)O[0x58/8])(s);
    u64& now=*(u64*)(s+0x58); const u64 was=now; now+=g[touch->touch/8+2]%7; u64 r=((F)O[0x58/8])(s); now=was; return r; }      // the colour is picked from the microseconds: a few extra per anemone, or all 54 would match
// Time this script file costs: every 30 s one line, all its objects together
static u64 timed(char* s,F real){ static volatile LONG64 sum,worst,calls; static LONG64 hz,since; LARGE_INTEGER a,b; QueryPerformanceCounter(&a); u64 r=real(s); QueryPerformanceCounter(&b); LONG64 d=b.QuadPart-a.QuadPart;
    InterlockedAdd64(&sum,d); InterlockedIncrement64(&calls); if(d>worst) worst=d; static SRWLOCK l=SRWLOCK_INIT; if(!hz){ LARGE_INTEGER h; QueryPerformanceFrequency(&h); since=b.QuadPart; hz=h.QuadPart; }
    if(b.QuadPart-since>30*hz&&TryAcquireSRWLockExclusive(&l)){ if(b.QuadPart-since>30*hz){ say("time: %.3f ms per second, %lld ticks per second, slowest tick %.3f ms",sum*1000./(b.QuadPart-since),calls*hz/(b.QuadPart-since),worst*1000./hz); since=b.QuadPart; sum=calls=worst=0; } ReleaseSRWLockExclusive(&l); } return r; }
template<int N> static u64 slot(char* s,u64 b,u64 c,u64 d){ return isparked((u64)s)?0:((F)O[N/8])(s,b,c,d); }
static u64 plaintick(char* s){ return isparked((u64)s)?0:timed(s,(F)O[0x58/8]); }
// The game asks how many steps still run and never calls a script again that says 0 (exe+0x1045d66): a waiting touch object must say 1.
static u64 touchtimed(char* s){ if(isparked((u64)s)) return 0; u64 r=timed(s,(F)&touchtick); return (int)r>0?r:1; }
static u64 e178(u64,u64* a,u64,uint32_t* n){ *a=0; *n=0; return 0; }
static const int same[][2]={{0x20,0x20},{0x28,0x28},{0x30,0x30},{0x38,0x38},{0x40,0x40},{0x48,0x48},{0x50,0x50},{0x58,0x58},{0x78,0x68},{0x80,0x70},{0x88,0x78},{0xa0,0xa8},{0xb8,0xc0},{0xc0,0xd0},{0xc8,0xd8},{0xd0,0xe0},{0xd8,0xe8},{0xe0,0xf0},{0x138,0x158},{0x140,0x160},{0x148,0x168},{0x150,0x170},{0x158,0x180},{0x160,0x188},{0x168,0x190},{0x170,0x198}};
extern "C" __declspec(dllexport) void setup_bindings(u64* t){
    T=t; wchar_t p[MAX_PATH],q[MAX_PATH]; GetModuleFileNameW(self,p,MAX_PATH); wchar_t* n=wcsrchr(p,L'\\'); *n++=0;
    swprintf(logp,MAX_PATH,L"%s\\y2019\\%s.log",p,n); swprintf(q,MAX_PATH,L"%s\\y2019\\%s",p,n); { wchar_t old[MAX_PATH]; swprintf(old,MAX_PATH,L"%s.prev",logp); MoveFileExW(logp,old,MOVEFILE_REPLACE_EXISTING); }
    HMODULE m=LoadLibraryW(q); F old=m?(F)GetProcAddress(m,"setup_bindings"):0;
    if(!old){ say("original not loaded, error %lu",GetLastError()); return; }
    base=(u64)m; chest=!_wcsnicmp(n,L"5442ec552f4ac964",16); for(auto& k:KINDS) if(!_wcsnicmp(n,k.id,16)) touch=&k; pearl=touch==KINDS; early=touch==KINDS+2; grabkind=touch==KINDS+1||touch==KINDS+2; O[0]=(u64)&look; O[1]=(u64)&look1; O[2]=(u64)&reg; O[3]=(u64)&regget; O[0x60/8]=(u64)&quiet1; O[0x68/8]=(u64)&quiet2; O[0x70/8]=(u64)&quiet3; old(O);
    for(auto& s:same) t[s[1]/8]=O[s[0]/8];
    t[0x28/8]=(u64)&slot<0x28>; t[0x30/8]=(u64)&slot<0x30>; t[0x38/8]=(u64)&slot<0x38>; t[0x40/8]=(u64)&slot<0x40>; t[0x48/8]=(u64)&slot<0x48>; t[0x58/8]=touch?(u64)&touchtimed:(u64)&plaintick;
    t[0x50/8]=(u64)&c50; t[0x80/8]=(u64)&c80; t[0x88/8]=(u64)&c88; t[0xb0/8]=(u64)&cb0; t[0xb8/8]=(u64)&cb8; t[0x178/8]=(u64)&e178;
    if(touch==KINDS+1) t[0x188/8]=(u64)&onevent;      // marimba
    t[0x90/8]=t[0x98/8]=t[0xa0/8]=t[0xc8/8]=(u64)&zero;
    say("ready, %d game functions wrapped",nk); }
extern "C" __declspec(dllexport) u64 shim_test(char* f,void* real){ return ((F)wrap((u64)real))(f); }
BOOL WINAPI DllMain(HMODULE h,DWORD r,void*){ if(r==DLL_PROCESS_ATTACH) self=h; return 1; }
