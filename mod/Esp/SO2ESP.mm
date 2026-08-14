#import "SO2ESP.h"
#import "../5Toubun/dobby.h"
#import "../IMGUI/imgui.h"
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include <dlfcn.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <os/lock.h>
#include <string>

struct Il2CppDomain; struct Il2CppAssembly; struct Il2CppImage; struct Il2CppClass; struct Il2CppType; struct FieldInfo; struct MethodInfo;
struct Vec3 { float x,y,z; };

namespace {
constexpr int kMaxPlayers = 64;
constexpr float kStandingHeight = 1.72f;
struct Il2CppArrayLayout { void* klass; void* monitor; void* bounds; uintptr_t maxLength; };
struct Snapshot { float bx,by,tx,ty,d; int sw,sh; bool visible; };

static Snapshot gSnapshots[kMaxPlayers]{};
static os_unfair_lock gLock = OS_UNFAIR_LOCK_INIT;
static std::atomic<bool> gEnabled{false}, gStarted{false}, gReady{false};
static std::string gStatus = "waiting for IL2CPP";
static void* gPlayers[kMaxPlayers]{};
static int gPlayerCount=0, gTicks=0;
static void* gLastCamera=nullptr;

using domain_get_t=Il2CppDomain*(*)();
using domain_get_assemblies_t=const Il2CppAssembly**(*)(const Il2CppDomain*,size_t*);
using assembly_get_image_t=const Il2CppImage*(*)(const Il2CppAssembly*);
using class_from_name_t=Il2CppClass*(*)(const Il2CppImage*,const char*,const char*);
using image_get_class_count_t=size_t(*)(const Il2CppImage*);
using image_get_class_t=Il2CppClass*(*)(const Il2CppImage*,size_t);
using class_get_name_t=const char*(*)(Il2CppClass*);
using class_get_method_from_name_t=const MethodInfo*(*)(Il2CppClass*,const char*,int);
using class_get_type_t=const Il2CppType*(*)(Il2CppClass*);
using type_get_object_t=void*(*)(const Il2CppType*);
using class_get_fields_t=FieldInfo*(*)(Il2CppClass*,void**);
using field_get_type_t=const Il2CppType*(*)(FieldInfo*);
using field_get_offset_t=size_t(*)(FieldInfo*);
using type_get_name_t=char*(*)(const Il2CppType*);
using il2cpp_free_t=void(*)(void*);

static domain_get_t pDomainGet=nullptr; static domain_get_assemblies_t pAssemblies=nullptr; static assembly_get_image_t pImage=nullptr;
static class_from_name_t pClassFromName=nullptr; static image_get_class_count_t pClassCount=nullptr; static image_get_class_t pImageClass=nullptr; static class_get_name_t pClassName=nullptr;
static class_get_method_from_name_t pMethod=nullptr; static class_get_type_t pClassType=nullptr; static type_get_object_t pTypeObject=nullptr;
static class_get_fields_t pFields=nullptr; static field_get_type_t pFieldType=nullptr; static field_get_offset_t pFieldOffset=nullptr; static type_get_name_t pTypeName=nullptr; static il2cpp_free_t pFree=nullptr;

template<class T> static bool Sym(T& out,const char* n,bool required=true) {
    out=(T)dlsym(RTLD_DEFAULT,n);
    if(!out) out=(T)DobbySymbolResolver(nullptr,n);
    if(!out){ std::string u="_"; u+=n; out=(T)DobbySymbolResolver(nullptr,u.c_str()); }
    if(!out && required){ gStatus=std::string("missing IL2CPP symbol: ")+n; return false; }
    return true;
}

static bool InitIl2Cpp(){
    static bool done=false; if(done) return true;
    if(!Sym(pDomainGet,"il2cpp_domain_get") || !Sym(pAssemblies,"il2cpp_domain_get_assemblies") || !Sym(pImage,"il2cpp_assembly_get_image") || !Sym(pClassFromName,"il2cpp_class_from_name") || !Sym(pMethod,"il2cpp_class_get_method_from_name") || !Sym(pClassType,"il2cpp_class_get_type") || !Sym(pTypeObject,"il2cpp_type_get_object") || !Sym(pFields,"il2cpp_class_get_fields") || !Sym(pFieldType,"il2cpp_field_get_type") || !Sym(pFieldOffset,"il2cpp_field_get_offset") || !Sym(pTypeName,"il2cpp_type_get_name")) return false;
    Sym(pClassCount,"il2cpp_image_get_class_count",false); Sym(pImageClass,"il2cpp_image_get_class",false); Sym(pClassName,"il2cpp_class_get_name",false); Sym(pFree,"il2cpp_free",false);
    Il2CppDomain* d=pDomainGet(); if(!d){gStatus="IL2CPP domain is null"; return false;} size_t n=0; if(!pAssemblies(d,&n)||!n){gStatus="IL2CPP assemblies not ready"; return false;} done=true; return true;
}

static Il2CppClass* FindClass(const char* ns,const char* name){
    Il2CppDomain* d=pDomainGet(); size_t n=0; const Il2CppAssembly** a=pAssemblies(d,&n);
    for(size_t i=0;i<n;i++){ const Il2CppImage* im=pImage(a[i]); if(!im)continue; if(Il2CppClass* c=pClassFromName(im,ns?ns:"",name))return c; }
    if(pClassCount&&pImageClass&&pClassName) for(size_t i=0;i<n;i++){ const Il2CppImage* im=pImage(a[i]); if(!im)continue; size_t cc=pClassCount(im); for(size_t j=0;j<cc;j++){ Il2CppClass* c=pImageClass(im,j); const char* cn=c?pClassName(c):nullptr; if(cn&&strcmp(cn,name)==0)return c; }}
    return nullptr;
}
static const MethodInfo* Method(Il2CppClass* c,const char* n,int argc){return c?pMethod(c,n,argc):nullptr;}
static void* MethodPtr(const MethodInfo* m){ if(!m)return nullptr; void* const* s=(void* const*)m; for(int i=0;i<2;i++){Dl_info info{}; if(s[i]&&dladdr(s[i],&info))return s[i];} return nullptr; }
static void* TypeObject(Il2CppClass* c){ const Il2CppType* t=c?pClassType(c):nullptr; return t?pTypeObject(t):nullptr; }
static size_t FieldByType(Il2CppClass* c,const char* fragment){ if(!c)return SIZE_MAX; void* it=nullptr; while(FieldInfo* f=pFields(c,&it)){ const Il2CppType* t=pFieldType(f); char* raw=t?pTypeName(t):nullptr; if(raw){ std::string s(raw); if(pFree)pFree(raw); if(s.find(fragment)!=std::string::npos)return pFieldOffset(f); }} return SIZE_MAX; }

static Il2CppClass *cPlayer=nullptr,*cMainCam=nullptr,*cPhoton=nullptr,*cComponent=nullptr,*cTransform=nullptr,*cCamera=nullptr,*cScreen=nullptr,*cObject=nullptr;
static void* playerType=nullptr;
static size_t offPhoton=SIZE_MAX,offMainCam=SIZE_MAX,offUnityCam=SIZE_MAX;
static const MethodInfo *miGetTransform=nullptr,*miGetPosition=nullptr,*miGetMain=nullptr,*miW2S=nullptr,*miWidth=nullptr,*miHeight=nullptr,*miIsMine=nullptr,*miFind=nullptr;
using GetTransformFn=void*(*)(void*,const MethodInfo*); using GetPositionFn=Vec3(*)(void*,const MethodInfo*); using GetMainFn=void*(*)(const MethodInfo*); using W2SFn=Vec3(*)(void*,Vec3,const MethodInfo*); using GetIntFn=int(*)(const MethodInfo*); using IsMineFn=bool(*)(void*,const MethodInfo*); using FindFn=void*(*)(void*,const MethodInfo*);
static GetTransformFn fGetTransform=nullptr; static GetPositionFn fGetPosition=nullptr; static GetMainFn fGetMain=nullptr; static W2SFn fW2S=nullptr; static GetIntFn fWidth=nullptr,fHeight=nullptr; static IsMineFn fIsMine=nullptr; static FindFn fFind=nullptr;

static void* ReadPtr(void* o,size_t off){ return (!o||off==SIZE_MAX)?nullptr:*(void**)((uint8_t*)o+off); }
static float Dist(const Vec3&a,const Vec3&b){float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return sqrtf(x*x+y*y+z*z);}
static bool IsMine(void* p){void* v=ReadPtr(p,offPhoton);return v&&fIsMine?fIsMine(v,miIsMine):false;}

static void RefreshPlayers(){
    if(!fFind||!playerType)return; void* arr=fFind(playerType,miFind); if(!arr){gPlayerCount=0;return;}
    auto* a=(Il2CppArrayLayout*)arr; uintptr_t n=a->maxLength; if(n>kMaxPlayers)n=kMaxPlayers; void** v=(void**)((uint8_t*)arr+sizeof(Il2CppArrayLayout));
    gPlayerCount=0; for(uintptr_t i=0;i<n;i++)if(v[i])gPlayers[gPlayerCount++]=v[i]; for(int i=gPlayerCount;i<kMaxPlayers;i++)gPlayers[i]=nullptr;
}

static void Tick(){
    Snapshot next[kMaxPlayers]{}; if(!gEnabled.load()||!gReady.load()){os_unfair_lock_lock(&gLock);memset(gSnapshots,0,sizeof(gSnapshots));os_unfair_lock_unlock(&gLock);return;}
    if(++gTicks>=12||gPlayerCount==0){gTicks=0;RefreshPlayers();}
    void* local=nullptr; for(int i=0;i<gPlayerCount&&fIsMine;i++)if(IsMine(gPlayers[i])){local=gPlayers[i];break;}
    void* cam=fGetMain?fGetMain(miGetMain):nullptr; if(!cam&&local&&offMainCam!=SIZE_MAX&&offUnityCam!=SIZE_MAX)cam=ReadPtr(ReadPtr(local,offMainCam),offUnityCam); if(cam)gLastCamera=cam; if(!cam)cam=gLastCamera; if(!cam)return;
    int sw=fWidth(miWidth),sh=fHeight(miHeight); if(sw<=0||sh<=0)return;
    Vec3 cp{}; bool haveCP=false; if(void* ct=fGetTransform(cam,miGetTransform)){cp=fGetPosition(ct,miGetPosition);haveCP=true;}
    int out=0; for(int i=0;i<gPlayerCount&&out<kMaxPlayers;i++){
        void* p=gPlayers[i]; if(!p||p==local)continue; void* tr=fGetTransform(p,miGetTransform); if(!tr)continue; Vec3 feet=fGetPosition(tr,miGetPosition); if(!local&&haveCP&&Dist(cp,feet)<0.8f)continue;
        Vec3 head=feet; head.y+=kStandingHeight; Vec3 b=fW2S(cam,feet,miW2S),t=fW2S(cam,head,miW2S); if(b.z<=0.05f||t.z<=0.05f)continue;
        next[out++]={b.x,b.y,t.x,t.y,haveCP?Dist(cp,feet):0.0f,sw,sh,true};
    }
    os_unfair_lock_lock(&gLock); memcpy(gSnapshots,next,sizeof(next)); os_unfair_lock_unlock(&gLock);
}

static void WriteReport(){
    @autoreleasepool { NSDictionary* r=@{@"version":[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"]?:@"unknown",@"status":@"runtime IL2CPP resolver",@"PlayerController.PhotonView":offPhoton==SIZE_MAX?@"not-found":[NSString stringWithFormat:@"0x%llx",(unsigned long long)offPhoton],@"PlayerController.PlayerMainCamera":offMainCam==SIZE_MAX?@"not-found":[NSString stringWithFormat:@"0x%llx",(unsigned long long)offMainCam]}; NSData* d=[NSJSONSerialization dataWithJSONObject:r options:NSJSONWritingPrettyPrinted error:nil]; if(d)[d writeToFile:[NSHomeDirectory() stringByAppendingPathComponent:@"Documents/so2_esp_resolved.json"] atomically:YES]; }
}

static bool Resolve(){
    if(!InitIl2Cpp())return false;
    cPlayer=FindClass("Axlebolt.Standoff.Player","PlayerController"); cMainCam=FindClass("Axlebolt.Standoff.Player","PlayerMainCamera"); cPhoton=FindClass("","PhotonView"); cComponent=FindClass("UnityEngine","Component"); cTransform=FindClass("UnityEngine","Transform"); cCamera=FindClass("UnityEngine","Camera"); cScreen=FindClass("UnityEngine","Screen"); cObject=FindClass("UnityEngine","Object");
    if(!cPlayer||!cComponent||!cTransform||!cCamera||!cScreen||!cObject){gStatus="required classes not ready";return false;}
    playerType=TypeObject(cPlayer); if(!playerType){gStatus="PlayerController System.Type failed";return false;}
    miGetTransform=Method(cComponent,"get_transform",0); miGetPosition=Method(cTransform,"get_position",0); miGetMain=Method(cCamera,"get_main",0); miW2S=Method(cCamera,"WorldToScreenPoint",1); miWidth=Method(cScreen,"get_width",0); miHeight=Method(cScreen,"get_height",0); miFind=Method(cObject,"FindObjectsOfType",1); if(cPhoton)miIsMine=Method(cPhoton,"get_isMine",0);
    fGetTransform=(GetTransformFn)MethodPtr(miGetTransform); fGetPosition=(GetPositionFn)MethodPtr(miGetPosition); fGetMain=(GetMainFn)MethodPtr(miGetMain); fW2S=(W2SFn)MethodPtr(miW2S); fWidth=(GetIntFn)MethodPtr(miWidth); fHeight=(GetIntFn)MethodPtr(miHeight); fFind=(FindFn)MethodPtr(miFind); fIsMine=(IsMineFn)MethodPtr(miIsMine);
    if(!fGetTransform||!fGetPosition||!fW2S||!fWidth||!fHeight||!fFind){gStatus="required Unity method pointer missing";return false;}
    offPhoton=FieldByType(cPlayer,"PhotonView"); offMainCam=FieldByType(cPlayer,"PlayerMainCamera"); if(cMainCam)offUnityCam=FieldByType(cMainCam,"UnityEngine.Camera");
    gReady.store(true); gStatus="ready: PlayerController + W2S auto-resolved"; RefreshPlayers(); WriteReport(); return true;
}

@interface SO2Ticker:NSObject @property(nonatomic,strong) CADisplayLink* link; +(instancetype)shared; -(void)start; -(void)tick:(CADisplayLink*)x; @end
@implementation SO2Ticker
+(instancetype)shared{static SO2Ticker* s;static dispatch_once_t o;dispatch_once(&o,^{s=[SO2Ticker new];});return s;}
-(void)start{if(self.link)return;self.link=[CADisplayLink displayLinkWithTarget:self selector:@selector(tick:)];if(@available(iOS 15.0,*))self.link.preferredFrameRateRange=CAFrameRateRangeMake(30,120,60);[self.link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];}
-(void)tick:(CADisplayLink*)x{(void)x;Tick();}
@end

static void Bootstrap(){ if(gReady.load())return; if(Resolve()){[[SO2Ticker shared] start];return;} dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(1*NSEC_PER_SEC)),dispatch_get_main_queue(),^{Bootstrap();}); }
}

void SO2ESP_Start(){bool e=false;if(!gStarted.compare_exchange_strong(e,true))return;dispatch_async(dispatch_get_main_queue(),^{Bootstrap();});}
void SO2ESP_SetEnabled(bool e){gEnabled.store(e);} bool SO2ESP_IsEnabled(){return gEnabled.load();} const char* SO2ESP_Status(){return gStatus.c_str();}

void SO2ESP_Render(ImDrawList* dl,const ImVec2& ds){
    if(!dl||!gEnabled.load())return; Snapshot local[kMaxPlayers]; os_unfair_lock_lock(&gLock);memcpy(local,gSnapshots,sizeof(local));os_unfair_lock_unlock(&gLock);
    for(const Snapshot&s:local){if(!s.visible||s.sw<=0||s.sh<=0)continue;float sx=ds.x/s.sw,sy=ds.y/s.sh,bx=s.bx*sx,by=ds.y-s.by*sy,tx=s.tx*sx,ty=ds.y-s.ty*sy,h=fabsf(by-ty);if(h<3||h>ds.y*2)continue;float w=h*.43f,cx=(bx+tx)*.5f;ImVec2 a(cx-w*.5f,ty),b(cx+w*.5f,by);ImU32 white=IM_COL32(255,255,255,235),black=IM_COL32(0,0,0,210);dl->AddRect(ImVec2(a.x-1,a.y-1),ImVec2(b.x+1,b.y+1),black,0,0,3);dl->AddRect(a,b,white,0,0,1.4f);char text[32];snprintf(text,sizeof(text),"%.0fm",s.d);ImVec2 ts=ImGui::CalcTextSize(text),tp(cx-ts.x*.5f,by+3);dl->AddText(ImVec2(tp.x+1,tp.y+1),black,text);dl->AddText(tp,white,text);}
}
