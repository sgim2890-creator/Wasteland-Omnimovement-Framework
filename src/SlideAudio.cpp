#include "SlideAudio.h"
#include <windows.h>
#include <objbase.h>
#include <bcrypt.h>
#include <xaudio2.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <memory>
#include <new>

namespace wof {
namespace {
using ID=std::uint64_t;
constexpr unsigned staleMs=200;
constexpr wchar_t files[][56]={
    L"Data\\sound\\fx\\ZKFluidMovement\\SlideHitGround.wav",
    L"Data\\sound\\fx\\ZKFluidMovement\\SlideMoving.wav",
    L"Data\\sound\\fx\\WOF\\SlideEquipment.wav",
    L"Data\\sound\\fx\\WOF\\SlideExit.wav"
};
constexpr char hashes[][65]={
    "5b5c0d07d0f131ceb8237233624321602de4b48e0bbedb2fd547c314006813eb",
    "a8b8e44a0acccf01c7e4fd345c2845373bf5ccebd35d2bcd59a67e7f70176ec2"
};
bool hashMatches(BYTE* bytes,DWORD length,const char* expected){
    BYTE digest[32]{};
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,bytes,length,digest,32)<0)return false;
    constexpr char hex[]="0123456789abcdef";
    for(unsigned i=0;i<32;++i)
        if(hex[digest[i]>>4]!=expected[2*i]||hex[digest[i]&15]!=expected[2*i+1])return false;
    return true;
}
DWORD sizeAt(const BYTE* p){
    DWORD size;
    std::memcpy(&size,p,sizeof size);
    return size;
}
struct Clip {
    WAVEFORMATEX format{};
    std::unique_ptr<BYTE[]> bytes;
    XAUDIO2_BUFFER buffer{};
    // RIFF PCM only. Unknown metadata chunks are skipped, not submitted.
    bool parse(BYTE* data,DWORD size){
        if(size<44||std::memcmp(data,"RIFF",4)||sizeAt(data+4)!=size-8||
           std::memcmp(data+8,"WAVE",4))return false;
        WAVEFORMATEX wave{};
        XAUDIO2_BUFFER b{};
        bool haveFormat=false;
        DWORD at=12;
        while(at<size){
            if(size-at<8)return false;
            const auto tag=data+at;
            const DWORD n=sizeAt(tag+4);
            at+=8;
            if(n>size-at||((n&1)&&n==size-at))return false;
            if(!std::memcmp(tag,"fmt ",4)){
                if(haveFormat||(n!=16&&n!=18))return false;
                haveFormat=true;
                std::memcpy(&wave,data+at,n);
            }else if(!std::memcmp(tag,"data",4)){
                if(!n||b.pAudioData)return false;
                b.pAudioData=data+at;b.AudioBytes=n;
            }
            at+=n+(n&1);
        }
        if(!haveFormat||!b.AudioBytes||wave.wFormatTag!=WAVE_FORMAT_PCM||wave.cbSize||
           (wave.nChannels!=1&&wave.nChannels!=2)||wave.wBitsPerSample!=16||
           wave.nSamplesPerSec<8000||wave.nSamplesPerSec>96000||
           wave.nBlockAlign!=2*wave.nChannels||b.AudioBytes%wave.nBlockAlign||
           wave.nAvgBytesPerSec!=wave.nSamplesPerSec*wave.nBlockAlign||
           b.AudioBytes>4*wave.nAvgBytesPerSec)return false;
        b.Flags=XAUDIO2_END_OF_STREAM; // Deliberately never loop.
        format=wave;buffer=b;
        return true;
    }
    // Prepare one bounded voice per layer at startup. Only these two
    // hash-verified, 48k stereo PCM sources have known envelope landmarks.
    bool prepare(unsigned i){
        if(i>=2)return true;
        if(format.nSamplesPerSec!=48000||format.nBlockAlign!=4)return false;
        if(i==0){
            // The impact crest is at ~660ms. Start 60ms earlier with a
            // short attack, rather than playing the long muted prelude.
            constexpr unsigned skip=28800;
            if(buffer.AudioBytes!=96256*4)return false;
            buffer.pAudioData+=skip*4;buffer.AudioBytes-=skip*4;
            auto* hit=const_cast<BYTE*>(buffer.pAudioData);
            for(int j=0;j<240*2;++j){
                short v;std::memcpy(&v,hit+2*j,2);v=short(v*(j/2)/240);
                std::memcpy(hit+2*j,&v,2);
            }
            return true;
        }
        if(buffer.AudioBytes!=110592*4)return false;
        // Crossfade the moving portion before its silent tail. The last
        // section retains the original tail. Never submit a looping voice.
        constexpr int begin=14400,end=76800,mix=9600,step=end-begin-mix;
        constexpr int frames=110592+3*step;
        std::unique_ptr<BYTE[]> out(new(std::nothrow) BYTE[frames*4]);
        if(!out)return true; // keep the verified single pass
        const auto* src=buffer.pAudioData;
        std::memcpy(out.get(),src,end*4);
        for(int pass=0;pass<3;++pass){
            BYTE* to=out.get()+4*(end-mix+pass*step);
            for(int j=0;j<mix*2;++j){
                short a,b;
                std::memcpy(&a,to+2*j,2);std::memcpy(&b,src+4*begin+2*j,2);
                const float t=float(j/2)/float(mix-1),w=t*t*(3-2*t);
                const short v=short(std::lerp(float(a),float(b),w));
                std::memcpy(to+2*j,&v,2);
            }
            std::memcpy(to+4*mix,src+4*(begin+mix),4*(pass==2?110592-begin-mix:step));
        }
        bytes=std::move(out);buffer.pAudioData=bytes.get();buffer.AudioBytes=frames*4;
        return true;
    }
    bool load(unsigned i){
        wchar_t path[MAX_PATH]{};
        const DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if(!n||n>=MAX_PATH)return false;
        auto base=std::wcsrchr(path,L'\\');
        if(!base)return false;
        ++base;
        const auto remaining=MAX_PATH-static_cast<size_t>(base-path);
        if(std::wcslen(files[i])>=remaining||wcscpy_s(base,remaining,files[i]))return false;
        HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                             OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE)return false;
        LARGE_INTEGER length{};
        DWORD read=0;
        if(GetFileType(f)==FILE_TYPE_DISK&&GetFileSizeEx(f,&length)&&
           length.QuadPart>=44&&length.QuadPart<=2*1024*1024)
            bytes.reset(new(std::nothrow) BYTE[length.LowPart]);
        const bool ok=bytes&&ReadFile(f,bytes.get(),length.LowPart,&read,nullptr)&&read==length.LowPart;
        CloseHandle(f);
        return ok&&(i>=2||hashMatches(bytes.get(),read,hashes[i]))&&parse(bytes.get(),read)&&prepare(i);
    }
};

struct Command {
    ID id=0, at=0;
    std::array<float,4> gain{};
};
struct Receipt { ID id=0; SlideAudioStatus status{}; };
struct Guard {
    SRWLOCK& lock;
    explicit Guard(SRWLOCK& s):lock(s){AcquireSRWLockExclusive(&lock);}
    ~Guard(){ReleaseSRWLockExclusive(&lock);}
};
// The worker alone touches COM, XAudio voices and clip memory. The input
// callback exchanges only one current command. Superseded audio is dropped.
SRWLOCK lifecycle=SRWLOCK_INIT, mailbox=SRWLOCK_INIT;
HANDLE threadHandle=nullptr,wake=nullptr,initialized=nullptr;
Command latest;
bool quit=false;
const char* result="notInitialized";
unsigned available=0;
std::array<Receipt,4> recent{};

struct Mixer {
    HMODULE module=nullptr;
    IXAudio2* engine=nullptr;
    IXAudio2MasteringVoice* mastering=nullptr;
    Clip clips[4];
    IXAudio2SourceVoice* voices[4]{};
    float gains[4]{};
    unsigned loaded=0;
    Receipt current;
    bool retired=false;

    const char* open(){
        for(unsigned i=0;i<4;++i)
            if(clips[i].load(i))loaded|=1u<<i;
        if((loaded&3)!=3)return "missingOrInvalidZK14Wav";
        module=LoadLibraryExW(L"XAudio2_9.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!module)return "missingSystemXAudio29";
        using Create=HRESULT(WINAPI*)(IXAudio2**,UINT32,XAUDIO2_PROCESSOR);
        const auto create=std::bit_cast<Create>(GetProcAddress(module,"XAudio2Create"));
        if(!create||FAILED(create(&engine,0,XAUDIO2_DEFAULT_PROCESSOR)))return "audioEngineUnavailable";
        if(FAILED(engine->CreateMasteringVoice(&mastering)))return "audioDeviceUnavailable";
        return "ready";
    }
    void release(unsigned i){
        auto& v=voices[i];
        if(!v)return;
        v->Stop();
        v->FlushSourceBuffers();
        v->DestroyVoice();
        v=nullptr;
        ++current.status.released;
        current.status.active&=~(1u<<i);
    }
    void publish(){
        if(!current.id)return;
        Guard lock(mailbox);
        if(recent[0].id!=current.id){
            for(unsigned i=3;i>0;--i)recent[i]=recent[i-1];
        }
        recent[0]=current;
    }
    void stop(){
        for(unsigned i=0;i<4;++i)release(i);
        retired=true;
        publish();
    }
    ~Mixer(){
        stop();
        if(mastering)mastering->DestroyVoice();
        if(engine)engine->Release();
        if(module)FreeLibrary(module);
    }
    void update(const Command& c){
        if(!c.id||GetTickCount64()-c.at>=staleMs){
            if(!retired)stop();
            return;
        }
        if(c.id!=current.id){
            if(!retired)stop();
            current={c.id,{}};
            retired=false;
        }
        if(retired)return;
        auto& status=current.status;
        for(unsigned i=0;i<4;++i){
            const unsigned bit=1u<<i;
            const float level=c.gain[i];
            auto& v=voices[i];
            if(level<=0){release(i);continue;}
            if(v){
                XAUDIO2_VOICE_STATE state{};
                v->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
                if(!state.BuffersQueued)release(i);
                else if(gains[i]!=level){
                    if(FAILED(v->SetVolume(level))){status.failed|=bit;release(i);}
                    else gains[i]=level;
                }
                continue;
            }
            if((status.started|status.failed)&bit){
                if(status.started&bit)status.suppressed|=bit;
                continue;
            }
            if(!(loaded&bit)||FAILED(engine->CreateSourceVoice(&v,&clips[i].format))){
                status.failed|=bit;continue;
            }
            ++status.created;
            if(FAILED(v->SetVolume(level))||FAILED(v->SubmitSourceBuffer(&clips[i].buffer))||
               FAILED(v->Start())){
                status.failed|=bit;release(i);continue;
            }
            status.active|=bit;status.started|=bit;gains[i]=level;
        }
        publish();
    }
};

void run(){
    const bool com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
    {
        Mixer mixer;
        const char* why=com?mixer.open():"workerComUnavailable";
        const bool ready=mixer.mastering!=nullptr;
        {
            Guard lock(mailbox);
            result=why;
            available=ready?mixer.loaded:0;
        }
        SetEvent(initialized);
        while(ready){
            const DWORD timeout=mixer.current.id&&!mixer.retired?16:INFINITE;
            if(WaitForSingleObject(wake,timeout)==WAIT_FAILED)break;
            Command c;
            {
                Guard lock(mailbox);
                if(quit)break;
                c=latest;
            }
            mixer.update(c);
        }
        Guard lock(mailbox);
        available=0;
    }
    if(com)CoUninitialize();
}
DWORD WINAPI worker(void* ownModule){
    run();
    FreeLibraryAndExitThread(static_cast<HMODULE>(ownModule),0);
}
void closeHandles(){
    if(threadHandle)CloseHandle(threadHandle);
    if(wake)CloseHandle(wake);
    if(initialized)CloseHandle(initialized);
    threadHandle=wake=initialized=nullptr;
}
float bounded(float value){return std::isfinite(value)?std::clamp(value,0.f,1.f):0.f;}
}

const char* initSlideAudio() noexcept {
    Guard lock(lifecycle);
    if(threadHandle)return result;
    wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    initialized=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!wake||!initialized){closeHandles();return "audioEventUnavailable";}
    HMODULE ownModule=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                          reinterpret_cast<LPCWSTR>(&lifecycle),&ownModule)){
        closeHandles();return "audioModuleUnavailable";
    }
    {
        Guard guard(mailbox);
        quit=false;recent={};latest={};available=0;
    }
    threadHandle=CreateThread(nullptr,0,worker,ownModule,0,nullptr);
    if(!threadHandle){FreeLibrary(ownModule);closeHandles();return "audioWorkerUnavailable";}
    if(WaitForSingleObject(initialized,1000)!=WAIT_OBJECT_0)return "initializing";
    return result;
}
void shutdownSlideAudio() noexcept {
    Guard lock(lifecycle);
    if(!threadHandle)return;
    {
        Guard guard(mailbox);
        quit=true;available=0;
        SetEvent(wake);
    }
    WaitForSingleObject(threadHandle,INFINITE);
    closeHandles();
}
unsigned slideAudioAvailable() noexcept {
    Guard lock(mailbox);
    return available;
}
SlideAudioStatus slideAudioStatus(ID session) noexcept {
    Guard lock(mailbox);
    for(const auto& x:recent)if(session&&x.id==session)return x.status;
    return {};
}
unsigned applySlideAudio(ID session,float master,float hit,float moving,float equipment,float exit) noexcept {
    Command c{session,GetTickCount64(),{hit,moving,equipment,exit}};
    const float volume=bounded(master);
    unsigned requested=0;
    for(unsigned i=0;i<4;++i){
        c.gain[i]=volume*bounded(c.gain[i]);
        if(c.gain[i]>0)requested|=1u<<i;
    }
    Guard lock(mailbox);
    if(!available||(!session&&!latest.id))return 0;
    const bool changed=c.id!=latest.id||c.gain!=latest.gain;
    latest=c;
    if(changed)SetEvent(wake);
    return session?requested&available:0;
}
}
