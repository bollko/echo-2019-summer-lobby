// The other players' hands. Every PC already gets them from the game for drawing the bodies (CR15RemotePlayerCS), so the
// anemones, the pearl and the conch answer to everybody without anything new being sent. Each PC works it out for itself.
// ponytail: a grip is "the game says that hand holds on to something" or a hand that stays on one spot for 0.25 s
struct Hand{ uint32_t user; float p[3],at[3]; u64 since; bool grip; };
static Hand others[64]; static int nothers; static u64 othertime; static bool nothers_off; static SRWLOCK olock=SRWLOCK_INIT;
struct GameCalls{ u64 body,node,place,actor; };      // exe+0x44cc40, +0x638830, +0x114db0, +0x49a660: the four calls the game itself makes to place a remote body
static int readothers(u64 cs,const GameCalls& g,u64 now,Hand* out){      // row: +8 actor place, +0xc physics body, +0x38 user, +0x8c flags (bits 5, 6: hand holds on), +0xf0 / +0x110 hands, relative to the body
    int n=0; u64 rows=*(u64*)(cs+0x100); int count=*(uint16_t*)(cs+0xfc); if(!rows) return 0;
    for(int i=0;i<count&&n<=62;i++){ char* r=(char*)rows+0x340ull*i; if(!*(u64*)(r+0x298)) continue;
        alignas(16) char tmp[0x80]={}; alignas(16) float t[16]={}; const float* base=0;
        u64 b=((F)g.body)(*(u64*)(cs+0x138),tmp,(u64)*(uint32_t*)(r+0xc)); u64 node=b?((F)g.node)(b):0;
        if(node) base=(const float*)((F)g.place)(node,t); else { ((F)g.actor)(*(u64*)(cs+0x148),t,(u64)*(uint32_t*)(r+8)); base=t+4; }
        for(int h=0;h<2;h++){ const float* o=(const float*)(r+(h?0x110:0xf0)); Hand& k=out[n++]; k={*(uint32_t*)(r+0x38)*2+h,{base[0]+o[0],base[1]+o[1],base[2]+o[2]}};
            const Hand* old=0; for(int j=0;j<nothers;j++) if(others[j].user==k.user) old=&others[j];
            float d=9; if(old){ float x=k.p[0]-old->at[0],y=k.p[1]-old->at[1],z=k.p[2]-old->at[2]; d=sqrtf(x*x+y*y+z*z); }
            if(d<0.04f){ memcpy(k.at,old->at,12); k.since=old->since; } else { memcpy(k.at,k.p,12); k.since=now; }
            k.grip=(*(uint32_t*)(r+0x8c)>>(5+h)&1)||now-k.since>=250000; } }
    return n; }
static u64 testcs; static GameCalls testcalls;
extern "C" __declspec(dllexport) void shim_others(u64 cs,GameCalls* g){ testcs=cs; testcalls=*g; }
static void collect(char* s){ u64 now=*(u64*)(s+0x58); if(nothers_off||now==othertime) return; AcquireSRWLockExclusive(&olock);
    if(now!=othertime&&!nothers_off){ static Hand fresh[64]; int n=0;
        __try{ u64 exe=(u64)GetModuleHandleW(0),cs=testcs; GameCalls g=testcs?testcalls:GameCalls{exe+0x44cc40,exe+0x638830,exe+0x114db0,exe+0x49a660};
            if(!cs&&!testinghands){ u64 x=*(u64*)(s+0x30); if(x&&(x=*(u64*)x)&&(x=*(u64*)(x+0x80))&&(x=*(u64*)(x+8))&&(x=*(u64*)(x+0x7af0))) cs=((F)(exe+0x105510))(x,0x999d680b6b01b67eull); }
            if(cs) n=readothers(cs,g,now,fresh);
            static int most; if(n>most){ most=n; say("other players' hands: %d, first at %.2f %.2f %.2f",n,fresh[0].p[0],fresh[0].p[1],fresh[0].p[2]); }
        } __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){ n=0; nothers_off=true; say("FAULT while reading other players' hands, own hands only from now on"); }
        memcpy(others,fresh,n*sizeof(Hand)); nothers=n; othertime=now; }
    ReleaseSRWLockExclusive(&olock); }
static int otherson(char* s,const float* c,float more,bool needgrip){ collect(s); int k=0; AcquireSRWLockShared(&olock);
    for(int i=0;i<nothers;i++){ const Hand& h=others[i]; float x=h.p[0]-c[0],y=h.p[1]-c[1],z=h.p[2]-c[2]; k+=(h.grip||!needgrip)&&sqrtf(x*x+y*y+z*z)<c[3]+more; } ReleaseSRWLockShared(&olock); return k; }
