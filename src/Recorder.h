#pragma once
#include "Core.h"
#include "Telemetry.h"
#include <cstdio>
#include <mutex>

namespace wof {
// The main thread closes each input frame before passing it to sample().
class Recorder {
public:
    Recorder() = default;
    ~Recorder();
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;
    bool open(const Settings&);
    void log(const char* fmt, ...);
    // Main-loop only. One timestamp and journal acquisition per pose burst.
    struct PoseBatch {
        char prefix[112]{},data[65536]{};
        size_t prefixSize=0,used=0;
        unsigned dropped=0;
        const char* deferredStamp=nullptr;
        bool disabled=false;
        void log(const char* fmt,...);
    };
    PoseBatch& beginPose();
    void endPose();
    PoseBatch& beginCamera(bool enabled);
    void endCamera();
    void poseCost(int stage,int detailMode,bool emitted,double engineUs,double diagUs,
                  uint64_t frame=0,int requestedStage=0);

    void sample(const Snapshot&, const Decision&, const Result&, unsigned zkPass, Counts counts={},
                void (*hud)(const char*)=nullptr);
    void configure(const Settings&);
    void reset();
    void flush();

private:
    friend struct RecorderFixture;
    bool openFiles(const Settings&, const wchar_t* dir);
    Settings cfg{};
    struct Journal;
    Journal* journal=nullptr;
    std::FILE* csv=nullptr;
    std::mutex logMutex,csvMutex;
    PoseBatch poseBatch{},cameraBatch{};
    struct Cost { unsigned engine,diag; bool emitted; };
    Cost costs[64]{};
    int costCount=0,costStage=0,costTrace=0;
    unsigned lostPoseRows=0;
    void drainCost();
    uint64_t nextJournalFlush=0;
    void checkpointJournal(bool immediate);
    struct ForwardTrace {
        const char* previous="Unknown";
        const char* entry="none";
        const char* exit="none";
        double since=nanf32;
        float distance=nanf32,horizontal=nanf32;
        float angle=nanf32,error=nanf32,forward=nanf32,right=nanf32;
        float apBefore=nanf32,pitchDelta=nanf32,yawDelta=nanf32;
        int cameraChanged=-1;
        float correctionDelta=nanf32,frameMs=nanf32;
        const char* restart="none";
    } trace{};
    const char* lastOwner="Unknown";
    double forwardEdge=nanf32;
    Snapshot lastTick{};
    uint64_t lastPoseSession=0,lastPoseRequest=0;
    U correctionGraph=0;
    uint64_t correctionRequest=0;
    float previousCorrection=nanf32;
    double correctionTime=-1;
    struct Event {
        Snapshot s;
        Result r;
        float target;
        uint64_t writes,epoch,segment;
        Dir previous;
        ForwardTrace trace;
    };
    std::FILE* transitions=nullptr;
    std::array<Event,64> history{};
    std::array<Event,16> batch{};
    char bytes[65536]{};
    unsigned head=0,buffered=0,queued=0;
    double through=-1,lastDrain=0;
    void collect(const Snapshot&,const Decision&,const Result&,Counts);
    void drain(bool force=true);
    void enqueue(const Event&);
    char session[64]{};
    struct Key {
        P player, cell;
        U form;
        int camera, ground, weapon, gun;
        Dir dir;
        Stop stop;
        Yield external;
        bool sprint, vanilla, applied, virt, running, combat, calibrated;
        Phase phase;
        bool operator==(const Key&) const = default;
    } key{};
    bool keyed = false, linked = false, priorApplied = false;
    uint64_t segment = 0, priorSegment = 0, loggedSegment = 0;
    Snapshot prior{};
    double nextSample = 0, nextMessage = 0, nextFlush = 0, nextHUD = 0, nextPeriodic = 0;
    unsigned hudRevision=0;
    std::uint64_t hudProbe=0;
    int loggedLevel = -1;
    Telemetry metrics{};
    uint64_t epochId=1;
    unsigned loggedPass = 0;
    // A reference from one uninterrupted vanilla forward trial, for telemetry only.
    double trialTime = 0, trialDistance = 0, trialStart = 0;
    float trialZ = 0, trialYaw = 0, baseline = nanf32;
};
}
