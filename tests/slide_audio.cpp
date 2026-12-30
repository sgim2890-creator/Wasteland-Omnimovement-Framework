// Unit simulation of the mixer only. No XAudio device or WAV required.
#include <windows.h>
#include <objbase.h>
#include <xaudio2.h>
#include <cstdio>
#include <cmath>
struct VoiceMock {
    float gain=0;
    bool queued=false,fail=false;
    void Stop(){}
    void FlushSourceBuffers(){queued=false;}
    void DestroyVoice(){}
    HRESULT SetVolume(float x){gain=x;return S_OK;}
    HRESULT SubmitSourceBuffer(XAUDIO2_BUFFER* b){queued=b->LoopCount==0;return queued?S_OK:E_FAIL;}
    HRESULT Start(){return fail?E_FAIL:S_OK;}
    void GetState(XAUDIO2_VOICE_STATE* state,unsigned){state->BuffersQueued=queued;}
};
struct EngineMock {
    VoiceMock pool[4];
    unsigned count=0;
    HRESULT CreateSourceVoice(VoiceMock** out,WAVEFORMATEX*){
        if(count>=4)return E_FAIL;
        *out=&pool[count++];return S_OK;
    }
    HRESULT CreateMasteringVoice(VoiceMock**){return E_FAIL;}
    void Release(){}
};
#define IXAudio2 EngineMock
#define IXAudio2MasteringVoice VoiceMock
#define IXAudio2SourceVoice VoiceMock
#include "../src/SlideAudio.cpp"
#define REQUIRE(x) do{if(!(x)){std::printf("line=%d\n",__LINE__);return 2;}}while(false)
int main(){
    using namespace wof;
    for(unsigned i:{0u,1u}){
        Clip sample;
        sample.format.nSamplesPerSec=48000;sample.format.nBlockAlign=4;
        sample.buffer.AudioBytes=(i?110592:96256)*4;
        sample.bytes.reset(new BYTE[sample.buffer.AudioBytes]);
        std::memset(sample.bytes.get(),3,sample.buffer.AudioBytes);
        sample.buffer.pAudioData=sample.bytes.get();
        REQUIRE(sample.prepare(i)&&!sample.buffer.LoopCount);
        REQUIRE(sample.buffer.AudioBytes==4u*(i?110592+3*52800:96256-28800));
        if(i)for(unsigned j=0;j<sample.buffer.AudioBytes;++j)REQUIRE(sample.buffer.pAudioData[j]==3);
        else REQUIRE(sample.buffer.pAudioData[0]==0&&sample.buffer.pAudioData[1000]==3);
    }
    EngineMock e;
    Mixer m;
    m.loaded=available=3;
    m.engine=&e;
    wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    REQUIRE(applySlideAudio(20,.5f,.6f,.4f,0,0)==3);
    m.update(latest);
    REQUIRE(slideAudioStatus(20).started==3 && slideAudioStatus(20).active==3);
    REQUIRE(e.pool[0].gain==.3f && e.pool[1].gain==.2f);
    applySlideAudio(20,.75f,.6f,.4f,0,0);
    m.update(latest);
    REQUIRE(e.pool[1].gain==.3f && e.count==2);
    e.pool[0].queued=false;
    m.update(latest);
    REQUIRE(slideAudioStatus(20).active==2 && slideAudioStatus(20).released==1);
    m.update(latest);
    REQUIRE(slideAudioStatus(20).suppressed==1 && e.count==2);
    latest.at=GetTickCount64()-201;
    m.update(latest);
    REQUIRE(slideAudioStatus(20).active==0 && slideAudioStatus(20).released==2);
    applySlideAudio(20,.75f,.6f,.4f,0,0);
    m.update(latest);
    REQUIRE(e.count==2 && !slideAudioStatus(20).active);
    e.pool[3].fail=true;
    applySlideAudio(21,1,.6f,.4f,0,0);
    m.update(latest);
    auto r=slideAudioStatus(21);
    REQUIRE(r.started==1 && r.active==1 && r.failed==2 && r.created==2 && r.released==1);
    REQUIRE(slideAudioStatus(20).released==2);
    applySlideAudio(0,0,0,0,0,0);
    m.update(latest);
    REQUIRE(!slideAudioStatus(21).active && slideAudioStatus(21).released==2);
    closeHandles();
    std::puts("Simulated mixer tests passed. No device or user audio accessed.");
}
