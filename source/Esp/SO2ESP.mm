#import "SO2ESP.h"
#import "../IMGUI/imgui.h"
#import <Foundation/Foundation.h>
#import <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <os/lock.h>
#include <string>

extern "C" void* DobbySymbolResolver(const char* image_name, const char* symbol_name);
extern "C" int DobbyHook(void* address, void* replace_call, void** origin_call);

struct Il2CppDomain; struct Il2CppAssembly; struct Il2CppImage; struct Il2CppClass; struct Il2CppType; struct FieldInfo; struct MethodInfo;
struct Vec3 { float x,y,z; };

namespace {
constexpr int kMaxPlayers = 64;
constexpr float kStandingHeight = 1.72f;
constexpr CFTimeInterval kStaticPlayerTTL = 2.0;

// Verified against the decrypted iOS App Store build:
// Standoff 2 0.39.2 (CFBundleVersion 3897), Unity 6000.3.5f1.
constexpr uintptr_t kRvaPlayerUpdate       = 0x393FFF4;
constexpr uintptr_t kRvaPlayerOnDestroy    = 0x393C9F4;
constexpr uintptr_t kRvaComponentTransform = 0x6D529A0;
constexpr uintptr_t kRvaTransformPosition  = 0x6D6A820;
constexpr uintptr_t kRvaCameraMain         = 0x6CFD7BC;
constexpr uintptr_t kRvaWorldToScreen      = 0x6CFCD74;
constexpr uintptr_t kRvaScreenWidth        = 0x6D0C720;
constexpr uintptr_t kRvaScreenHeight       = 0x6D0C760;
constexpr size_t kOffPlayerMainCamera      = 0xE8;
constexpr size_t kOffMainCameraUnityCamera = 0x20;
constexpr uint8_t kUnity0392Uuid[16] = {
    0x22,0xAB,0x9E,0xC2,0x79,0x4C,0x30,0x81,
    0x98,0x45,0x89,0xCE,0xA4,0xB5,0x68,0xBC
};

struct Il2CppArrayLayout { void* klass; void* monitor; void* bounds; uintptr_t maxLength; };
struct Snapshot { float bx,by,tx,ty,d; int sw,sh; bool visible; };
enum class ResolveMode : int { None=0, Runtime=1, Static0392=2 };

static Snapshot gSnapshots[kMaxPlayers]{};
static os_unfair_lock gSnapshotLock = OS_UNFAIR_LOCK_INIT;
static os_unfair_lock gPlayerLock = OS_UNFAIR_LOCK_INIT;
static std::atomic<bool> gEnabled{false}, gStarted{false}, gReady{false};
static std::atomic<int> gMode{(int)ResolveMode::None};
static std::string gStatus = "waiting for IL2CPP";
static void* gPlayers[kMaxPlayers]{};
static CFAbsoluteTime gPlayerSeen[kMaxPlayers]{};
static int gPlayerCount=0, gTicks=0;
static void* gLastCamera=nullptr;
static CFAbsoluteTime gLastResolveAttempt=0;
static bool gStaticHookAttempted=false;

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
using GetTransformFn=void*(*)(void*,const MethodInfo*); using GetPositionFn=Vec3(*)(void*,const MethodInfo*); using GetMainFn=void*(*)(const MethodInfo*); using W2SFn=Vec3(*)(void*,Vec3,const MethodInfo*); using GetIntFn=int(*)(const MethodInfo*); using IsMineFn=bool(*)(void*,const MethodInfo*); using FindFn=void*(*)(void*,const MethodInfo*); using PlayerVoidFn=void(*)(void*,const MethodInfo*);
static GetTransformFn fGetTransform=nullptr; static GetPositionFn fGetPosition=nullptr; static GetMainFn fGetMain=nullptr; static W2SFn fW2S=nullptr; static GetIntFn fWidth=nullptr,fHeight=nullptr; static IsMineFn fIsMine=nullptr; static FindFn fFind=nullptr;
static PlayerVoidFn oPlayerUpdate=nullptr,oPlayerOnDestroy=nullptr;

static void* ReadPtr(void* o,size_t off){ return (!o||off==SIZE_MAX)?nullptr:*(void**)((uint8_t*)o+off); }
static float Dist(const Vec3&a,const Vec3&b){float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return sqrtf(x*x+y*y+z*z);}
static bool IsMine(void* p){void* v=ReadPtr(p,offPhoton);return v&&fIsMine?fIsMine(v,miIsMine):false;}

static void TrackPlayer(void* p){
    if(!p)return;
    CFAbsoluteTime now=CFAbsoluteTimeGetCurrent();
    os_unfair_lock_lock(&gPlayerLock);
    for(int i=0;i<gPlayerCount;i++) if(gPlayers[i]==p){gPlayerSeen[i]=now;os_unfair_lock_unlock(&gPlayerLock);return;}
    if(gPlayerCount<kMaxPlayers){gPlayers[gPlayerCount]=p;gPlayerSeen[gPlayerCount]=now;gPlayerCount++;}
    os_unfair_lock_unlock(&gPlayerLock);
}

static void ForgetPlayer(void* p){
    if(!p)return;
    os_unfair_lock_lock(&gPlayerLock);
    for(int i=0;i<gPlayerCount;i++) if(gPlayers[i]==p){
        for(int j=i+1;j<gPlayerCount;j++){gPlayers[j-1]=gPlayers[j];gPlayerSeen[j-1]=gPlayerSeen[j];}
        gPlayerCount--;gPlayers[gPlayerCount]=nullptr;gPlayerSeen[gPlayerCount]=0;break;
    }
    os_unfair_lock_unlock(&gPlayerLock);
}

static void hkPlayerUpdate(void* self,const MethodInfo* method){TrackPlayer(self);if(oPlayerUpdate)oPlayerUpdate(self,method);}
static void hkPlayerOnDestroy(void* self,const MethodInfo* method){ForgetPlayer(self);if(oPlayerOnDestroy)oPlayerOnDestroy(self,method);}

static void RefreshPlayers(){
    if(!fFind||!playerType)return;
    void* arr=fFind(playerType,miFind); if(!arr)return;
    auto* a=(Il2CppArrayLayout*)arr; uintptr_t n=a->maxLength; if(n>kMaxPlayers)n=kMaxPlayers; void** v=(void**)((uint8_t*)arr+sizeof(Il2CppArrayLayout));
    os_unfair_lock_lock(&gPlayerLock);
    gPlayerCount=0; CFAbsoluteTime now=CFAbsoluteTimeGetCurrent();
    for(uintptr_t i=0;i<n;i++)if(v[i]){gPlayers[gPlayerCount]=v[i];gPlayerSeen[gPlayerCount]=now;gPlayerCount++;}
    for(int i=gPlayerCount;i<kMaxPlayers;i++){gPlayers[i]=nullptr;gPlayerSeen[i]=0;}
    os_unfair_lock_unlock(&gPlayerLock);
}

static int CopyPlayers(void** out){
    int count=0; CFAbsoluteTime now=CFAbsoluteTimeGetCurrent(); ResolveMode mode=(ResolveMode)gMode.load();
    os_unfair_lock_lock(&gPlayerLock);
    if(mode==ResolveMode::Static0392){
        int write=0;
        for(int i=0;i<gPlayerCount;i++) if(gPlayers[i] && now-gPlayerSeen[i]<=kStaticPlayerTTL){
            gPlayers[write]=gPlayers[i];gPlayerSeen[write]=gPlayerSeen[i];out[count++]=gPlayers[i];write++;
        }
        for(int i=write;i<gPlayerCount;i++){gPlayers[i]=nullptr;gPlayerSeen[i]=0;}
        gPlayerCount=write;
    } else {
        for(int i=0;i<gPlayerCount&&count<kMaxPlayers;i++) if(gPlayers[i])out[count++]=gPlayers[i];
    }
    os_unfair_lock_unlock(&gPlayerLock);
    return count;
}

static bool PlayerOwnsCamera(void* p,void* camera){
    if(!p||!camera||offMainCam==SIZE_MAX||offUnityCam==SIZE_MAX)return false;
    return ReadPtr(ReadPtr(p,offMainCam),offUnityCam)==camera;
}

static void Tick(){
    Snapshot next[kMaxPlayers]{};
    if(!gEnabled.load()||!gReady.load()){os_unfair_lock_lock(&gSnapshotLock);memset(gSnapshots,0,sizeof(gSnapshots));os_unfair_lock_unlock(&gSnapshotLock);return;}
    ResolveMode mode=(ResolveMode)gMode.load();
    if(mode==ResolveMode::Runtime && (++gTicks>=12||gPlayerCount==0)){gTicks=0;RefreshPlayers();}

    void* players[kMaxPlayers]{}; int playerCount=CopyPlayers(players);
    void* cam=fGetMain?fGetMain(miGetMain):nullptr;
    if(cam)gLastCamera=cam; if(!cam)cam=gLastCamera; if(!cam)return;

    void* local=nullptr;
    for(int i=0;i<playerCount;i++) if(fIsMine&&IsMine(players[i])){local=players[i];break;}
    if(!local) for(int i=0;i<playerCount;i++) if(PlayerOwnsCamera(players[i],cam)){local=players[i];break;}

    int sw=fWidth?fWidth(miWidth):0,sh=fHeight?fHeight(miHeight):0; if(sw<=0||sh<=0)return;
    Vec3 cp{}; bool haveCP=false; if(fGetTransform&&fGetPosition) if(void* ct=fGetTransform(cam,miGetTransform)){cp=fGetPosition(ct,miGetPosition);haveCP=true;}
    int out=0;
    for(int i=0;i<playerCount&&out<kMaxPlayers;i++){
        void* p=players[i]; if(!p||p==local)continue;
        void* tr=fGetTransform?fGetTransform(p,miGetTransform):nullptr; if(!tr)continue;
        Vec3 feet=fGetPosition(tr,miGetPosition); if(!local&&haveCP&&Dist(cp,feet)<0.8f)continue;
        Vec3 head=feet; head.y+=kStandingHeight;
        Vec3 b=fW2S(cam,feet,miW2S),t=fW2S(cam,head,miW2S); if(b.z<=0.05f||t.z<=0.05f)continue;
        next[out++]={b.x,b.y,t.x,t.y,haveCP?Dist(cp,feet):0.0f,sw,sh,true};
    }
    os_unfair_lock_lock(&gSnapshotLock); memcpy(gSnapshots,next,sizeof(next)); os_unfair_lock_unlock(&gSnapshotLock);
}

static void WriteReport(NSString* mode){
    @autoreleasepool {
        NSDictionary* r=@{
            @"version":[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"]?:@"unknown",
            @"build":[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleVersion"]?:@"unknown",
            @"mode":mode?:@"unknown",
            @"PlayerController.PhotonView":offPhoton==SIZE_MAX?@"not-found":[NSString stringWithFormat:@"0x%llx",(unsigned long long)offPhoton],
            @"PlayerController.PlayerMainCamera":offMainCam==SIZE_MAX?@"not-found":[NSString stringWithFormat:@"0x%llx",(unsigned long long)offMainCam],
            @"PlayerMainCamera.Camera":offUnityCam==SIZE_MAX?@"not-found":[NSString stringWithFormat:@"0x%llx",(unsigned long long)offUnityCam]
        };
        NSData* d=[NSJSONSerialization dataWithJSONObject:r options:NSJSONWritingPrettyPrinted error:nil];
        if(d)[d writeToFile:[NSHomeDirectory() stringByAppendingPathComponent:@"Documents/so2_esp_resolved.json"] atomically:YES];
    }
}

static bool ResolveRuntime(){
    if(!InitIl2Cpp())return false;
    cPlayer=FindClass("Axlebolt.Standoff.Player","PlayerController"); cMainCam=FindClass("Axlebolt.Standoff.Player","PlayerMainCamera"); cPhoton=FindClass("","PhotonView"); cComponent=FindClass("UnityEngine","Component"); cTransform=FindClass("UnityEngine","Transform"); cCamera=FindClass("UnityEngine","Camera"); cScreen=FindClass("UnityEngine","Screen"); cObject=FindClass("UnityEngine","Object");
    if(!cPlayer||!cComponent||!cTransform||!cCamera||!cScreen||!cObject){gStatus="required classes not ready";return false;}
    playerType=TypeObject(cPlayer); if(!playerType){gStatus="PlayerController System.Type failed";return false;}
    miGetTransform=Method(cComponent,"get_transform",0); miGetPosition=Method(cTransform,"get_position",0); miGetMain=Method(cCamera,"get_main",0); miW2S=Method(cCamera,"WorldToScreenPoint",1); miWidth=Method(cScreen,"get_width",0); miHeight=Method(cScreen,"get_height",0); miFind=Method(cObject,"FindObjectsOfType",1); if(cPhoton)miIsMine=Method(cPhoton,"get_isMine",0);
    fGetTransform=(GetTransformFn)MethodPtr(miGetTransform); fGetPosition=(GetPositionFn)MethodPtr(miGetPosition); fGetMain=(GetMainFn)MethodPtr(miGetMain); fW2S=(W2SFn)MethodPtr(miW2S); fWidth=(GetIntFn)MethodPtr(miWidth); fHeight=(GetIntFn)MethodPtr(miHeight); fFind=(FindFn)MethodPtr(miFind); fIsMine=(IsMineFn)MethodPtr(miIsMine);
    if(!fGetTransform||!fGetPosition||!fW2S||!fWidth||!fHeight||!fFind){gStatus="required Unity method pointer missing";return false;}
    offPhoton=FieldByType(cPlayer,"PhotonView"); offMainCam=FieldByType(cPlayer,"PlayerMainCamera"); if(cMainCam)offUnityCam=FieldByType(cMainCam,"UnityEngine.Camera");
    gMode.store((int)ResolveMode::Runtime);gReady.store(true);gStatus="ready: runtime IL2CPP autoresolver";RefreshPlayers();WriteReport(@"runtime");return true;
}

static bool HeaderHasVerifiedUnityUuid(const mach_header* raw){
    if(!raw || raw->magic!=MH_MAGIC_64)return false;
    auto* h=reinterpret_cast<const mach_header_64*>(raw);
    const uint8_t* cursor=reinterpret_cast<const uint8_t*>(h)+sizeof(mach_header_64);
    for(uint32_t i=0;i<h->ncmds;i++){
        auto* cmd=reinterpret_cast<const load_command*>(cursor);
        if(!cmd || cmd->cmdsize<sizeof(load_command))return false;
        if(cmd->cmd==LC_UUID && cmd->cmdsize>=sizeof(uuid_command)){
            auto* u=reinterpret_cast<const uuid_command*>(cmd);
            return memcmp(u->uuid,kUnity0392Uuid,sizeof(kUnity0392Uuid))==0;
        }
        cursor+=cmd->cmdsize;
    }
    return false;
}

static bool FindUnityFrameworkSlide(intptr_t& slide,bool& uuidMatch){
    uint32_t count=_dyld_image_count();
    for(uint32_t i=0;i<count;i++){
        const char* n=_dyld_get_image_name(i); if(!n)continue;
        if(strstr(n,"UnityFramework.framework/UnityFramework")||strstr(n,"/UnityFramework")){
            slide=_dyld_get_image_vmaddr_slide(i);
            uuidMatch=HeaderHasVerifiedUnityUuid(_dyld_get_image_header(i));
            return true;
        }
    }
    return false;
}

static bool IsVerified0392Build(){
    @autoreleasepool {
        NSString* version=[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
        NSString* build=[[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleVersion"] description];
        return [version isEqualToString:@"0.39.2"] && [build isEqualToString:@"3897"];
    }
}

static bool InstallStatic0392(){
    intptr_t slide=0; bool uuidMatch=false;
    if(!FindUnityFrameworkSlide(slide,uuidMatch)){gStatus="waiting for UnityFramework";return false;}
    if(!IsVerified0392Build()&&!uuidMatch){gStatus="static fallback refuses unknown UnityFramework build";return false;}
    if(gStaticHookAttempted)return false;
    gStaticHookAttempted=true;

    auto addr=[slide](uintptr_t rva)->void*{return reinterpret_cast<void*>(static_cast<uintptr_t>(slide)+rva);};
    fGetTransform=(GetTransformFn)addr(kRvaComponentTransform);
    fGetPosition=(GetPositionFn)addr(kRvaTransformPosition);
    fGetMain=(GetMainFn)addr(kRvaCameraMain);
    fW2S=(W2SFn)addr(kRvaWorldToScreen);
    fWidth=(GetIntFn)addr(kRvaScreenWidth);
    fHeight=(GetIntFn)addr(kRvaScreenHeight);
    offMainCam=kOffPlayerMainCamera;offUnityCam=kOffMainCameraUnityCamera;offPhoton=SIZE_MAX;
    miGetTransform=miGetPosition=miGetMain=miW2S=miWidth=miHeight=nullptr;
    fFind=nullptr;fIsMine=nullptr;playerType=nullptr;

    int updateResult=DobbyHook(addr(kRvaPlayerUpdate),(void*)hkPlayerUpdate,(void**)&oPlayerUpdate);
    if(updateResult!=0||!oPlayerUpdate){gStatus="0.39.2 static hook failed - relaunch Standoff with JIT";return false;}

    int destroyResult=DobbyHook(addr(kRvaPlayerOnDestroy),(void*)hkPlayerOnDestroy,(void**)&oPlayerOnDestroy);
    gMode.store((int)ResolveMode::Static0392);gReady.store(true);
    gStatus=destroyResult==0?"ready: iOS 0.39.2 static resolver":"ready: iOS 0.39.2 static resolver (destroy hook unavailable)";
    WriteReport(@"static-0.39.2");
    return true;
}

static void TryResolveIfNeeded(){
    if(!gStarted.load()||gReady.load())return;
    CFAbsoluteTime now=CFAbsoluteTimeGetCurrent(); if(now-gLastResolveAttempt<1.0)return; gLastResolveAttempt=now;
    if(ResolveRuntime())return;
    InstallStatic0392();
}
}

void SO2ESP_Start(){gStarted.store(true);}
void SO2ESP_SetEnabled(bool e){gEnabled.store(e);}
bool SO2ESP_IsEnabled(){return gEnabled.load();}
const char* SO2ESP_Status(){return gStatus.c_str();}

void SO2ESP_Render(ImDrawList* dl,const ImVec2& ds){
    TryResolveIfNeeded();
    Tick();
    if(!dl||!gEnabled.load())return;
    Snapshot local[kMaxPlayers]; os_unfair_lock_lock(&gSnapshotLock);memcpy(local,gSnapshots,sizeof(local));os_unfair_lock_unlock(&gSnapshotLock);
    for(const Snapshot&s:local){
        if(!s.visible||s.sw<=0||s.sh<=0)continue;
        float sx=ds.x/s.sw,sy=ds.y/s.sh,bx=s.bx*sx,by=ds.y-s.by*sy,tx=s.tx*sx,ty=ds.y-s.ty*sy,h=fabsf(by-ty);
        if(h<3||h>ds.y*2)continue;
        float w=h*.43f,cx=(bx+tx)*.5f;
        ImVec2 a(cx-w*.5f,ty),b(cx+w*.5f,by);
        ImU32 white=IM_COL32(255,255,255,235),black=IM_COL32(0,0,0,210);
        dl->AddRect(ImVec2(a.x-1,a.y-1),ImVec2(b.x+1,b.y+1),black,0,0,3);
        dl->AddRect(a,b,white,0,0,1.4f);
        char text[32]; snprintf(text,sizeof(text),"%.0fm",s.d);
        ImVec2 ts=ImGui::CalcTextSize(text),tp(cx-ts.x*.5f,by+3);
        dl->AddText(ImVec2(tp.x+1,tp.y+1),black,text);dl->AddText(tp,white,text);
    }
}


void SO2ESP_Update() {
    Tick();
}

int SO2ESP_CopySnapshots(SO2ESPSnapshot* out, int maxCount) {
    if (!out || maxCount <= 0) return 0;
    int count = 0;
    os_unfair_lock_lock(&gSnapshotLock);
    for (int i = 0; i < kMaxPlayers && count < maxCount; ++i) {
        const Snapshot& s = gSnapshots[i];
        if (!s.visible) continue;
        out[count++] = {s.bx, s.by, s.tx, s.ty, s.d, s.sw, s.sh, s.visible};
    }
    os_unfair_lock_unlock(&gSnapshotLock);
    return count;
}
