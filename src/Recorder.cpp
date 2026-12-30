#include "Recorder.h"
#include "SlideEntry.h"
#include "Inertia.h"
#include <windows.h>
#include <shlobj.h>
#include <cstdarg>
#include <charconv>
#include <cstring>
#include <string_view>
#include <type_traits>
#include <share.h>
#include <memory>

namespace wof {
namespace {
constexpr char header[] =
    "session,ms,frame,prevFrame,camera,yaw,pitch,actorYaw,forward,right,sprint,vanilla,state,dir,"
    "desiredX,desiredY,appliedX,appliedY,x,y,z,vx,vy,speed,actualDeg,errorDeg,baseline,ratio,"
    "ap,ground,weapon,animation,zk,external,reason,backend,failure,level,intervalMs,segment,"
    "virtualSprint,effectiveSprint,originalSpeed,requestedSpeed,appliedSpeed,experiment,gunState,weaponForm,"
    "timestamp,pluginVersion,runtimeVersion,cameraId,flags,actions,threshold,APcharge,debit,request,"
    "yield,nativeGate,zkPass,cap,dt,run,toggled,callback,prevApplied,blend,localRad,pitchSource,"
    "graphSprint,graphPosture,graphLocomotion,graphDriven,actorPitch,sneakEdge,jumpEdge,"
    "inCombat,gameDt,referenceCap,referenceDrain,inputCalls,filterCalls,playerCalls,writeCalls,tableCalls,"
    "wrongCalls,staleCalls,guard,buttons,context,backCap,filterSpeed,previousSpeed,tableSeen,requested,backReference,controllerSpeed,"
    "owner,overlapBlocked,e2Stage,source,observedForward,observedRight,resumeAttempt,"
    "epochId,previousDirection,desiredDeg,inputChangeTimestampMs,timeSinceDirectionChange,"
    "cameraYawDeltaDeg,actorYawDeltaDeg,observedSpeed100ms,observedSpeed250ms,observedSpeed500ms,"
    "mixedWindowMask,baselineValid,baselineSpeed,baselineSampleCount,baselineDuration,baselineWeapon,"
    "baselineSource,baselineInvalidReason,baselineAge,baselineCandidateCount,baselineCandidateDuration,"
    "baselineCandidateReason,stableSegmentID,stableSegmentDuration,accelerationPhase,transitionPhase,"
    "slopeStatus,collisionStatus,restoreStatus,measurementValidity,exclusionReason,speedMultiplier,"
    "wofAccelerationApplied,returnSource,observationDt,stableMask,";

// to_chars keeps CSV decimal points independent of the locale used by the game.
struct Line {
    char data[8192];  // Bounded storage for either CSV schema.
    char* cursor = data;
    bool overflow = false;
    template<class T> void field(T value) {
        auto end = data + sizeof(data) - 2;
        if (overflow || cursor >= end) { overflow = true; return; }
        if (cursor != data) *cursor++ = ',';
        if constexpr (std::is_convertible_v<T, const char*>) {
            // All string fields are fixed labels, timestamps or hexadecimal IDs.
            const size_t n = std::strlen(value);
            if (n > static_cast<size_t>(end - cursor)) { overflow = true; return; }
            std::memcpy(cursor, value, n);
            cursor += n;
        } else {
            auto result = std::to_chars(cursor, end, +value);
            cursor = result.ptr;
            overflow = result.ec != std::errc{};
        }
    }
    template<class... T> void fields(T... values) { (field(values), ...); }
    bool write(std::FILE* file) {
        if (overflow) return false;
        *cursor++ = '\n';
        const auto length = static_cast<size_t>(cursor - data);
        return std::fwrite(data, 1, length, file) == length;
    }
};

constexpr char motionHeader[] =
    "activePreset,inertiaEnabled,inertiaState,directionChangeAngle,directionChangeTimestampMs,"
    "accelerationProgress,decelerationProgress,recoveryProgress,requestedRetention,effectiveRetention,"
    "boostFraction,baseSpeed,plannedSpeed,movementOwner,inertiaCancelReason,externalMovementDetected,"
    "entrySeconds,releaseSeconds,recoverySeconds,directionMemoryTime,releaseStartMs";
constexpr char eventHeader[] =
    "session,pluginVersion,timestamp,ms,frame,epochId,segment,camera,ground,weapon,weaponForm,gunState,dir,"
    "previousDirection,sprint,vanilla,run,buttons,reason,guard,external,owner,callback,wofAccelerationApplied,"
    "writeCalls,controllerSpeed,originalSpeed,requestedSpeed,appliedSpeed,x,y,z,yaw,actorYaw,forward,right,";
constexpr char forwardHeader[] =
    ",forwardMode,sprintIntent,forwardControl,previousMovementOwner,forwardEntryReason,forwardExitReason,"
    "forwardTransitionTimeMs,cameraX,cameraY,cameraZ,cameraRelativeX,cameraRelativeY,cameraRelativeZ,"
    "cameraDistance,worldFOV,fovAdjust,fovAnimator,zoomOffset,cameraProbe,apBefore,apAfter,sprintSuppressed,"
    "fovAdjustEnabled,candidateFOV,cameraFOV,cameraPitchDeltaDeg,cameraTransitionDetected,"
    "duplicateWriteBlocked,zkSlideState,externalYieldReason,forwardAdmission,preCollisionX,preCollisionY,preCollisionZ"
    ",pressCheck,previousRequest,beforeRequest,afterRequest,stanceBits,zoomExit,confirmedRun,secondaryHeld,otherCombatHeld"
    ",animationOwner,animationMode,desiredAnimationState,observedAnimationState,animationEnterRequested,"
    "animationEnterAccepted,animationExitRequested,animationExitAccepted,activeWeaponType,weaponDrawn,"
    "weaponLowered,isAiming,isFiring,isReloading,combatOverride,externalAnimationState,sprintResumeRequested,"
    "sprintResumeResult,apDrainOwner,wofAPDrained,vanillaAPDrained,externalAPDrained,animationFallbackReason,"
    "animationFailureReason,syncSprintState,animationSprint,graphSprintCamera,apGameDt,primaryHeld,wofAPBefore,wofAPAfter,"
    "releaseTag,animationEntryAttempt,animationEntryGateMask,animationEvaluatedMask,animationEntryRejectReason,"
    "animationGraphAvailable,animationDispatchRequested,animationDispatchExecuted,animationDispatchResult,"
    "animationTransitionObserved,animationExitResult,pendingAnimationAgeMs,animationRetryCount,animationCancelReason,"
    "animationStage,animationProvider,animationPhase,animationSourceLine,animationInputThread,animationTaskThread,"
    "apRequestedDrain,apDrainResult,apVerificationState,apFailureReason,apBlockedReason,apAfterNextUpdate,"
    "apObservedDelta,apRecoveryObserved,apBlockedDurationMs,apAutomaticRecovery,apDuplicateDrainPrevented,apVerifiedFrame,"
    "animationQueued,animationQueueFrame,animationDispatchFrame,animationQueueAgeMs,"
    "requestID,sprintGeneration,physicalSprintInput,movementInput,sprintOwner,previousSprintOwner,"
    "ownershipChangeReason,sprintLifecycle,actorSprintBefore,actorSprintAfter,graphSprintBefore,graphSprintAfter,"
    "startRequested,startDispatched,startAccepted,startConfirmed,stopRequested,stopDispatched,stopAccepted,"
    "stopConfirmed,stopPending,delayedActivation,recoveryRequested,recoveryResult,inputReleasedAt,actorStoppedAt,"
    "graphStoppedAt,observedHorizontalSpeed,observedHorizontalDisplacement,cameraGate,zkMovementState,"
    "startTimestamp,stopTimestamp,ownershipResult,cellHandoff,stopGuardArmed,firstStopRequestMs,"
    "firstStopDispatchMs,additionalStops,actorResidualMs,graphResidualMs,postStopDistanceXY,"
    "postStopDistancePartial,stopGuardResult,stopCancelledByNewInput,"
    "sprintSessionID,physicalShift,rawMoveX,rawMoveY,requestedDirection,actualDirection,directionError,"
    "horizontalSpeed,actorSprint,wofVirtualSprint,apOwner,stopRetryCount,transitionReason,"
    "diagonalAdmission,diagonalSuppressionReason,zkEligibility,externalMovementActive,"
    "filterLocalRad,observedForwardComponent,observedRightComponent,diagonalWindowDeg,"
    "poseRoute,poseRequest,poseNames,poseSent,poseAccepted,poseReason,poseHeld,poseGraphState,"
    "poseGeneration,previousPoseGraphState,poseLifecycleState,poseStartRequested,poseStartAccepted,"
    "poseStopRequested,poseStopAccepted,poseStopPending,poseStopRetryCount,poseStopAgeMs,poseStopFirstAttemptMs,"
    "transientActive,transientReason,transientDurationMs,graceRemainingMs,hardStopReason,cooldownReason,"
    "cooldownRemainingMs,cellIdentity,graphIdentity,actorIdentity,exhausted,zkTicket,zkTicketReason,"
    "continuityBreak,canDispatchPoseStop,poseOwner,"
    "rawInputX,rawInputY,rawVectorMagnitude,normalizedVectorMagnitude,cameraYaw,"
    "pelvisYaw,spineYaw,upperBodyYaw,weaponYaw,graphMovementDirection,"
    "engineInputSpeed,requestedSprintSpeed,filterOutputSpeed,actualHorizontalSpeed,forwardBaseline,"
    "speedRatio,directionalMultiplier,normalizationCount,inertiaProgress,accelerationResetReason,"
    "calibrationState,calibrationSeconds,diagonalReferenceXY,calibratedCommand,calibrationRamp,cellCruiseCarry,calibrationApplied,"
    "upperProbeStatus,upperProbeAgeMs,rootYaw,comYaw,spine2Yaw,chestYaw,neckYaw,headYaw,leftCollarYaw,rightCollarYaw,"
    "signedMovementAngle,normalizedMovementAngle,graphDirection,locomotionDirection,"
    "pelvisLocalYaw,pelvisWorldYaw,spineLocalYaw,spineWorldYaw,upperBodyRelativeYaw,"
    "correctionBefore,correctionAfter,finalRelativeYaw,graphDirectionTurns,graphAimEnabled,"
    "graphAimActive,graphAimHeadingRaw,graphSyncDirection,graphLocomotionState,"
    "leftFootX,leftFootY,rightFootX,rightFootY,legStatus,slideComZ,slidePelvisZ,slideLeftFootZ,slideRightFootZ,slideComForward,graphLeftTurnDeg,"
    "omniSessionID,godMode,poseAllowed,desiredPose,activePose,graphState,graphTransition,"
    "poseCorrection,poseCorrectionDelta,poseBlendWeight,poseRestartReason,frameTimeMs,poseTargetDeg,poseParentReadDeg,poseParentCommandDeg,poseParentResult,"
    "movementState,movementDirection,rawInputMagnitude,normalizedInputMagnitude,analogInputMagnitude,"
    "originalEngineSpeed,configuredTargetSpeed,effectiveTargetSpeed,filterInputSpeed,longitudinalSpeed,"
    "lateralSpeed,speedError,gameplayModifier,correctionMultiplier,timeTo90Percent,timeTo95Percent,"
    "angularVelocity,terrainSlope,collisionSuspected,calibrationEligible,calibrationRejectReason,"
    "externalMovementOwner,APDrain,unifiedActive,unifiedApplied,speedRejectReason,simDeltaMs,"
    "simulationSpeed,wallSpeed,speedCommand,calibrationBlocks,recommendedCorrection,encumbered,"
    "injuredLegs,leftMobility,rightMobility,gameplayReason,runPlaybackGraph,unifiedNative,unifiedTail,"
    "movementUpdateID,filterCallIndex,filterCallsThisUpdate,earlyCallsThisUpdate,writeGeneration,"
    "previousWriteValid,previousWriteID,previousWriteFrame,previousWrittenSpeed,previousWrittenX,previousWrittenY,"
    "previousWriteAgeMs,previousWriteSimSeconds,previousRawSpeed,previousMultiplier,incomingSpeed,incomingX,incomingY,"
    "rawSpeed,dampenTime,enginePreviousSpeed,enginePreviousLocalRad,expectedResidualSpeed,residualAbsoluteError,"
    "residualRelativeError,residualDirectionError,residualMatched,ownershipValid,ownershipRejectReason,"
    "ownershipClass,externalSpeedDetected,externalSpeedBypassed,sprintIntentActive,noCurrentWriteReason,"
    "waitingForValidWrite,animationRetryResult,simulationDeltaTime,realDeltaTime,qpcDeltaMs,"
    "filterIntervalMs,movementDeltaMs,timeRatio,engineTimeScale,unscaledDeltaMs,"
    "freeCostReason,enduranceCurrent,enduranceBase,costWeight,costBeforePerk,costAfterPerk,costQuote,costFinal,"
    "costWeightMult,costWeightBase,costEndMult,costEndBase,costDrainMult,actionPointsRate,ownershipBinding,"
    "retiringPose,pendingPose,handoffReason,handoffDurationMs,stopWatchdogActive,weaponBusyReason,handoffAuthorized,"
    "deltaZ,slopeAngleDeg,simulationSpeed3D,wallSpeed3D,adsSpeedApplied,sprintSpeedApplied,"
    "damperReference,damperForm,rawLocalRad,vectorResidualExpectedX,vectorResidualExpectedY,"
    "vectorResidualError,ownershipConfidence,vectorTurn,"
    "movementPreset,settingsRevision,settingsEnabled,vanillaReference,tacticalSprintActive,tacticalSprintRemaining,"
    "tacticalSprintCooldown,tacticalSprintAPMultiplier,tacticalSprintBlend,tacticalSprintReason,"
    "finalFilterWorldX,finalFilterWorldY,filterInputDot,filterInputErrorDeg,xyInputDot,"
    "slideSessionID,slideState,slideMode,slideInputTimeMs,slideEligibility,slideRejectReason,slideDirection,"
    "entryWorldDirection,actualWorldDirection,slideDirectionError,slideEntrySpeed,slideRequestedSpeed,"
    "slideActualSpeed,slideDistance,slideElapsed,normalizedSlideTime,slideEventSent,slideEventAccepted,"
    "slideIdleObserved,slideGraphDriven,rootMotionDetected,slideMovementOwner,slideAnimationOwner,"
    "slideAPOwner,slideAPBefore,slideAPAfter,fireInput,fireAccepted,ammoBefore,ammoAfter,actualShotDetected,"
    "adsActive,collisionDetected,cancelReason,recoveryState,slideExitReason,slideWatchdog,slideShadowSpeed,"
    "slideShadowDistance,slideWrite,slideDebit,slideMaskActive,slideOffRequest,slideMotionProof,slideTargetDistance,"
    "slideVK,slideForeground,slideKeyDown,slideKeyEdge,slideNativeEdge,slideInputRoute,slideWaiting,"
    "slidePhase,animationRequested,animationAccepted,graphEntered,graphExit,animationElapsed,physicalElapsed,"
    "animationPhysicsDeltaMs,entryBlendWeight,exitBlendWeight,pelvisHeight,pelvisRotation,spineRotation,"
    "upperBodyCorrection,weaponRotation,attackEvent,slideInterruptedByFire,entrySoundPlayed,frictionSoundActive,"
    "frictionVolume,equipmentSoundPlayed,exitSoundPlayed,surfaceMaterial,activeAudioHandles,duplicateSoundPrevented,"
    "audioSessionID,audioRequestedMask,audioStartedMask,audioFailedMask,audioHandlesCreated,audioHandlesReleased,"
    "audioAvailableMask,audioReason,reloadDuringSlide,slideAmmoGain,slideReturn,slideIdentity,ammoReserve,ammoForm,"
    "slideContact,slideRetiringSprintID,rightUpperArmYawRad,rightForearmYawRad,rightHandYawRad,"
    "slideSpineZ,slideChestZ,slideEntryWeight,slideEntryClockMs,slideEntryBlendMs,slideEntryCurve,"
    "slideEntryWrite,slideEntryRead,slideEntryPrior,slideAnticipationMs,slideEntryTarget,"
    "slideEntryFade,slideEntryFadeRead,slideEntryArmed,slideEntryResult,"
    "slideGlideMs,slideExitBlendMs,slideTotalMs,slideClipRate,slideClipRateRead,slideTimerRead,"
    "slidePoseStage,slideExitTarget,slideExitRead,slideExitResult,slideReleaseFadeRead,slideTargetClamped,"
    "slideGate,slideRecheckMs,slideAuthorized,slideSafeGround,slideWitnessMs,slideWitnessWindows,"
    "slideNativeDistance,slideNativeError,slideWitnessStatus,slideRequestWallMs,slideRequestSimMs,"
    "slideCleanupID,slideCleanup,slideDeferredSprint,slideActorBlockFlags,"
    "slidePollOffsetMs,slideEventOffsetMs,slideWriteOffsetMs";
constexpr char measurementHeader[] =
    ",runtimeBaselineValid,runtimeBaselineSpeed,runtimeConfidence,validationBaselineValid,validationBaselineSpeed,"
    "runtimeWindows,runtimeDuration,runtimeAge,runtimeReason,verticalTravelRatio,yawRateDeg,"
    "observedAcceleration,forwardAcceleration,rightAcceleration,accelerationX,accelerationY,motionTurnDeg,"
    "motionSpeed100ms,motionReason,reversalStrength,inputRightUnit,inputForwardUnit";
void eventStamp(uint64_t tick,char (&out)[32]){
    FILETIME utc{DWORD(tick),DWORD(tick>>32)},local{};
    SYSTEMTIME time{};
    if(!tick||!FileTimeToLocalFileTime(&utc,&local)||!FileTimeToSystemTime(&local,&time)){
        strcpy_s(out,"Unknown");return;
    }
    sprintf_s(out,"%04d-%02d-%02dT%02d:%02d:%02d.%03d",time.wYear,time.wMonth,time.wDay,
              time.wHour,time.wMinute,time.wSecond,time.wMilliseconds);
}
void dynamicsFields(Line& line,const Settings& cfg,const Snapshot& s,const Result& r,const Decision& d){
    const auto& m=s.motion;
    const auto& c=cfg.dynamics.curve;
    const auto* owner=movementOwner(s,r);
    const auto* cancel=std::strcmp(r.cancel,"none")?r.cancel:
        std::strcmp(r.failure,"none")?r.failure:m.cancel;
    const float effective=r.applied&&d.target>0?r.after/d.target:nanf32;
    const auto* external=s.graphDriven==1?"graphDriven":
        !std::strcmp(owner,"ExternalMovement")?"candidate":"Unknown";
    const auto* preset=m.enabled?presetNames[int(cfg.dynamics.preset)]:"Legacy";
    line.fields(preset,m.enabled,phaseNames[int(m.phase)],m.angle,m.changed*1000,m.entry,m.release,m.recovery,
                m.retention,effective,r.applied?r.fraction:0.f,r.controllerSpeed,
                std::isfinite(r.planned)?r.planned:r.applied?r.after:nanf32,owner,cancel,external,
                m.enabled&&cfg.dynamics.acceleration?c.entry:0.f,
                m.enabled&&cfg.dynamics.deceleration?c.release:0.f,m.seconds,m.enabled?c.memory:0.f,m.released*1000);
}

template<class T>
void forwardFields(Line& row,const Snapshot& s,const Result& r,const T& trace){
    const auto& c=s.camSample;
    const float x=c.x-s.pos.x,y=c.y-s.pos.y,z=c.z-s.pos.z;
    const bool duplicate=!r.applied&&((s.vanilla&&s.intent()&&s.managedRun())||
        !std::strcmp(r.failure,"sprintChanged"));
    row.fields(forwardNames[int(s.forwardMode)],s.intent(),r.applied&&s.move.dir==F,
        trace.previous,trace.entry,trace.exit,trace.since,c.x,c.y,c.z,x,y,z,std::hypot(x,y,z),
        c.worldFOV,c.adjust,c.animator,c.zoom,c.status,trace.apBefore,s.ap,s.suppressed,
        c.adjustEnabled,c.resolvedFOV,"Unknown",trace.pitchDelta,
        trace.cameraChanged<0?"Unknown":trace.cameraChanged?"changed":"sameState",
        duplicate,"Unknown",s.stop==Stop::external?s.guard:!std::strcmp(r.failure,"lowFilterOutput")?
            "lowFilterOutput":yields[int(s.external)],s.admission,c.preX,c.preY,c.preZ,
        s.pressCheck,s.previousRequest,s.beforeRequest,s.afterRequest,s.player?int(s.actions&0x3800u):-1,s.zoomExit,s.confirmedRun,s.secondaryHeld,s.otherCombatHeld);
    const auto& a=s.e4;
    auto flag=[](int v){return v<0?"Unknown":v?"1":"0";};
    row.fields(a.owner,animationNames[int(a.mode)],a.desired,
        a.sprinting<0?"Unknown":a.sprinting?"graphSprint":"graphNotSprinting",
        a.enter,flag(a.entered),a.exit,flag(a.exited),weaponLabel(a.weaponType),
        s.weapon==3?"1":s.weapon==0?"0":"Unknown",s.gun<0?"Unknown":flag(s.gun==2),
        s.gun<0?"Unknown":flag(s.gun==6||s.gun==8),s.gun<0?"Unknown":flag(s.gun==7||s.gun==8),
        s.gun<0?"Unknown":flag(s.gun==4),a.combat,a.driven,a.resumeRequest,
        a.resumeRequest?(r.applied?"applied":"notApplied"):a.resume,a.apOwner,s.debit,"Unknown","Unknown",
        a.fallback,a.failure,a.sync,a.sprinting,a.camera,s.gameDt,a.primary,a.debitBefore,a.debitAfter);
    const bool leaving=a.exit||!std::strcmp(a.stage,"ExitBlocked");
    row.fields("E8.0",a.attempt,a.failed,a.checked,a.gateReason,a.graphAvailable,
        a.queued||a.attempt||leaving,a.enter||a.exit,flag(leaving?a.exited:a.entered),
        flag(a.transition),flag(a.exited),a.ageMs,a.retries,a.cancel,a.stage,a.route,a.phase,
        a.gateLine,a.thread,a.taskThread,s.charge,a.apResult,a.apVerification,a.apFailure,a.apBlocked,
        a.apNext,a.apDelta,a.apRecovery,a.apBlockMs,a.apAutomatic,a.apDuplicatePrevented,a.apVerifiedFrame,
        a.queued,a.queueFrame,a.dispatchFrame,a.queueAgeMs);
    const auto& t=a.token;
    const char* zk=s.sneakEdge||s.external==Yield::slide?"slideCandidate":
        s.jumpEdge||s.external==Yield::traversal?"traversalCandidate":
        externalAnimation(s)?"externalCandidate":"Unknown";
    row.fields(t.id,t.generation,s.sprint,s.buttons&15u,t.owner,t.previous,t.reason,t.lifecycle,
        flag(t.actorBefore),s.player?flag(s.vanilla):"Unknown",flag(t.graphBefore),flag(a.sprinting),
        t.startRequest,a.enter,flag(a.entered),t.confirmed,t.stopRequest,a.exit,flag(a.exited),
        t.stopped,t.pending,t.delayed,t.recover,t.recovery,t.released,t.actorOff,t.graphOff,
        trace.horizontal,trace.distance,a.camera,zk,t.start,t.stop,t.result);
    auto elapsed=[&](double end,bool visible){
        if(!std::isfinite(t.firstStop))return double(nanf32);
        if(!std::isfinite(end)&&!visible)return double(nanf32);
        const double at=std::isfinite(end)?end:s.time*1000.;
        return at>=t.firstStop?at-t.firstStop:double(nanf32);
    };
    row.fields(t.cellHandoff,t.watchArmed,t.firstRequest,t.firstStop,t.extraStops,
               elapsed(t.actorOff,s.player&&s.vanilla),elapsed(t.graphOff,a.sprinting==1),
               std::isfinite(t.firstStop)?t.afterStopXY:nanf32,t.partialXY,t.watchResult,t.stopCancelled);
    const auto physical=mappedAxes(s.buttons);
    const auto key=mappedDirection(s.buttons);
    const bool diagonal=frontDiagonal(key);
    const bool virt=s.sprint&&r.applied&&!s.vanilla&&!nativeGraph(s)&&!s.motion.tail();
    const char* admission=!diagonal?"notDiagonal":!s.sprint?"notHeld":
        externalAnimation(s)?"external":s.stop!=Stop::ok?"suspended":
        t.pending&&(s.vanilla||nativeGraph(s))?"handoff":
        s.sector.fallback?(s.vanilla||nativeGraph(s)?"nativeResidual":
            virt?(s.sector.virtualDiagonal?"virtualDiagonal":"virtualFallback"):"awaitVirtualWrite"):
        t.proof&&s.vanilla&&a.sprinting==1?"ownedActive":
        s.vanilla?"nativeActive":t.id?"requested":virt?"virtual":"waiting";
    const char* why=!diagonal?"none":
        !s.sprint?"released":externalAnimation(s)?"external":s.stop!=Stop::ok?stops[int(s.stop)]:
        a.mode!=AnimationMode::OwnedSprintDirectional?"forwardOnly":
        t.pending&&(s.vanilla||nativeGraph(s))?"awaitingStop":
        !diagonalAxes(s)?"controllerMismatch":s.sector.virtualDiagonal?"virtualFirst":
        s.sector.fallback?"measuredDiagonalMismatch":
        std::strcmp(a.failure,"none")?a.failure:t.id?"none":a.fallback;
    row.fields(s.sector.session,s.sprint,physical.x,physical.y,labels[key],trace.angle,trace.error,
        trace.horizontal,s.player?flag(s.vanilla):"Unknown",virt,a.apOwner,
        t.extraStops,s.sector.edge,admission,why,s.sector.zk,externalAnimation(s),
        r.seen?r.local:nanf32,trace.forward,trace.right,s.sector.windowAngle);
    const auto& pose=s.pose;
    row.fields(pose.route,pose.request,pose.names,pose.sent,pose.accepted,pose.reason,pose.held,pose.graph);
    row.fields(pose.generation,pose.previousGraph,pose.phase,pose.entering,pose.entering?pose.accepted:-1,
        pose.leaving,pose.leaving?pose.accepted:-1,pose.pending,pose.retries,pose.stopAge,pose.stopAt,
        pose.transient,pose.gap,pose.heldMs,pose.graceLeft,pose.cause,pose.delay,pose.waitMs,
        pose.cellId,pose.graphKey,pose.actorId,pose.exhausted,s.zkTrace?flag(pose.ticket):"Unknown",s.zkTrace?s.sector.zk:"Unknown",pose.boundary,pose.stopSafe,
        pose.held?"WOF":pose.graph==48?"Unknown":"None");
    const auto& e=s.alignment;
    const bool sampled=s.player&&s.camera==8&&std::isfinite(s.right)&&std::isfinite(s.forward);
    const float length=sampled?std::hypot(s.right,s.forward):nanf32;
    const float normalized=sampled?std::hypot(s.move.unit.x,s.move.unit.y):nanf32;
    const auto ratio=e.baseline>0&&std::isfinite(trace.horizontal)?trace.horizontal/e.baseline:nanf32;
    // Graph Direction is a turn (0=F, .125=FR, .875=FL). Keep raw and signed angles.
    const auto& u=s.upper;
    const auto degrees=[](float value){return wrap(value)*180.f/pi;};
    const float gd=std::isfinite(u.direction)&&u.direction>=0&&u.direction<=1?
        degrees(u.direction*(2*pi)):nanf32;
    row.fields(sampled?s.right:nanf32,sampled?s.forward:nanf32,length,normalized,s.yaw,
        s.upper.pelvis,s.upper.spine1,s.upper.shoulders,s.upper.weapon,gd,
        r.controllerSpeed,s.vanilla?r.controllerSpeed:r.fullTarget,
        r.seen?((r.applied||r.unifiedWrite||s.slide.write)?r.after:r.before):nanf32,trace.horizontal,e.baseline,
        s.speed.active?s.speed.ratio:ratio,s.speed.permitted?s.speed.dir:r.applied?r.speedMultiplier:nanf32,sampled?int(length>1.0001f):-1,
        s.motion.entry,e.reset,e.state,e.window,e.diagonalXY,e.goal,e.ramp,e.carried,
        r.applied&&!std::strcmp(r.source,"measuredXY"),s.upper.status,s.upper.age,
        s.upper.root,s.upper.com,s.upper.spine2,s.upper.chest,
        s.upper.neck,s.upper.head,s.upper.leftCollar,s.upper.rightCollar);
    // Do not turn unknown or neutral input into a forward sample. Locomotion
    // here is the WOF request in camera space, not the active animation clip.
    const bool hasAxis=sampled&&s.move.dir!=None&&length>=.01f;
    const float movement=hasAxis?degrees(std::atan2(s.right,s.forward)):nanf32;
    const auto optional=[&](float value){
        if(std::isfinite(value))row.field(value);else row.field("Unknown");
    };
    optional(movement);
    optional(movement<0?movement+360.f:movement);
    optional(gd);
    optional(hasAxis?degrees(s.move.angle-s.yaw):nanf32);
    optional(degrees(u.pelvisLocal));optional(degrees(u.pelvis));
    optional(degrees(u.spineLocal));optional(degrees(u.spine1));
    optional(degrees(u.shoulders-s.actor));
    // Main-loop samples are not pre/post-DirectAt hooks or renderer proof.
    row.fields("Unknown","Unknown","Unknown");
    optional(u.direction);
    row.fields(flag(u.aimEnabled),flag(u.aimActive));
    optional(u.aimHeading);
    if(u.syncDirection>=0)row.field(u.syncDirection);else row.field("Unknown");
    if(u.locomotionState>=0)row.field(u.locomotionState);else row.field("Unknown");
    optional(u.leftFootX);optional(u.leftFootY);
    optional(u.rightFootX);optional(u.rightFootY);
    row.field(u.legStatus);
    optional(u.comZ);optional(u.pelvisZ);optional(u.leftFootZ);optional(u.rightFootZ);optional(u.comForward);
    optional(u.leftTurn);
    const bool desired=s.intent()&&s.sector.poseAllowed&&s.e4.mode==AnimationMode::OwnedSprintDirectional&&
        !externalAnimation(s)&&!s.e4.primary&&!s.secondaryHeld&&!s.otherCombatHeld;
    const auto wanted=!desired?"None":s.sector.virtualPose?"Omni":key==F?"Native":"None";
    const auto active=pose.graph==48&&s.vanilla?"Unknown":pose.graph==48?"Omni":
        s.vanilla&&a.sprinting==1?"Native":pose.graph>=0&&!s.vanilla&&a.sprinting==0?"None":"Unknown";
    row.fields(s.sector.omniSession,flag(s.godMode),s.sector.poseAllowed,wanted,active);
    if(pose.graph>=0)row.field(pose.graph);else row.field("Unknown");
    row.field(pose.previousGraph<0||pose.graph<0?"Unknown":pose.previousGraph==pose.graph?"same":
        pose.graph==48?"entered48":pose.previousGraph==48?"left48":"changed");
    optional(u.leftTurn);optional(trace.correctionDelta);
    row.fields("Unknown",trace.restart);
    optional(trace.frameMs);optional(u.turnGoal);
    optional(u.parentRead);optional(u.parentCommand);row.field(u.parentStatus);
    const auto& v=s.speed;
    row.fields(v.active?paceNames[int(v.state)]:"Unknown",sampled?labels[s.move.dir]:"Unknown");
    optional(length);optional(sampled?s.move.magnitude:nanf32);
    // The mapped axis alone cannot prove the device was a stick.
    optional(sampled&&!(s.buttons&15u)&&hasAxis?s.move.magnitude:nanf32);
    optional(r.controllerSpeed);optional(v.configured);optional(v.target);optional(r.filterSpeed);
    optional(v.longitudinal);optional(v.lateral);optional(v.error);optional(v.modifier);
    optional(v.permitted?v.correction:nanf32);optional(v.t90);optional(v.t95);
    optional(v.yawRate);optional(v.slope);
    row.fields(flag(v.collision),v.eligible,v.active?v.calReject:"disabled",
        s.external==Yield::slide?"slideCandidate":s.external==Yield::traversal?"traversalCandidate":
        externalAnimation(s)?"Unknown":"none",s.debit,v.active,r.unifiedWrite,
        !v.active?"disabled":!v.permitted?v.reject:r.speedSkip);
    optional(v.interval*1000);optional(v.sim);optional(v.wall);optional(v.command);
    row.field(v.blocks);optional(v.estimate);row.field(flag(v.encumbered));
    if(v.injured>=0)row.field(v.injured);else row.field("Unknown");
    optional(v.legLeft);optional(v.legRight);row.field(v.gameplay);optional(u.runPlayback);
    row.fields(v.native,v.tail);
    const auto& ev=r.evidence;
    const auto& clock=s.clock;
    const bool detail=clock.ownershipTrace;
    auto idField=[&](uint64_t id){
        if(id)row.field(id);else row.field("Unknown");
    };
    idField(ev.earlyCalls?ev.update:0);idField(ev.calls?ev.index:0);
    row.fields(ev.calls,ev.earlyCalls);
    idField(ev.write);
    row.field(detail?flag(ev.previous):"Unknown");
    idField(detail?ev.priorWrite:0);idField(detail?ev.priorFrame:0);
    // Actor-local XY reconstructed from the actual final scalar and angle.
    auto vectorFields=[&](float magnitude,float radians){
        optional(detail?magnitude:nanf32);
        if(detail&&std::isfinite(magnitude)&&std::isfinite(radians)){
            const auto unit=axis(radians);
            row.fields(unit.x*magnitude,unit.y*magnitude);
        }else row.fields("Unknown","Unknown");
    };
    vectorFields(ev.priorSpeed,ev.priorAngle);
    optional(detail?float(ev.ageMs):nanf32);optional(detail&&ev.priorWrite?float(ev.priorSim):nanf32);
    optional(detail?ev.priorRaw:nanf32);optional(detail?ev.priorMultiplier:nanf32);
    vectorFields(r.before,r.local);
    optional(detail?r.controllerSpeed:nanf32);optional(detail?clock.dampen:nanf32);
    optional(detail?r.previousSpeed:nanf32);optional(detail?ev.previousAngle:nanf32);
    optional(detail?ev.predicted:nanf32);optional(detail?ev.absolute:nanf32);
    optional(detail?ev.relative:nanf32);optional(detail?ev.degrees:nanf32);
    row.fields(detail?flag(ev.matched):"Unknown",detail?flag(ev.valid):"Unknown",
        detail?ev.reason:"Unknown",detail?ev.kind:"Unknown",
        detail?flag(ev.detected):"Unknown",detail?flag(ev.bypassed):"Unknown",
        s.intent(),a.noCurrentWriteReason,a.waitingForValidWrite,a.animationRetryResult);
    const bool timing=clock.timeTrace;
    optional(timing&&s.gameDt>0?s.gameDt:nanf32);optional(timing&&s.dt>0?s.dt:nanf32);
    optional(timing?float(clock.qpcMs):nanf32);optional(timing?float(ev.intervalMs):nanf32);
    optional(timing?ev.movementDt*1000:nanf32);optional(timing&&s.dt>0&&s.gameDt>0?s.gameDt/s.dt:nanf32);
    optional(timing?clock.scale:nanf32);optional(timing?clock.realEngineDt*1000:nanf32);
    const auto& cost=s.cost;
    row.field(clock.apTrace?cost.reason:"Unknown");
    optional(cost.endurance);optional(cost.baseEndurance);optional(cost.weight);
    optional(cost.before);optional(cost.after);optional(cost.quote);optional(cost.final);
    optional(cost.weightMult);optional(cost.weightBase);optional(cost.endMult);
    optional(cost.endBase);optional(cost.drain);
    optional(cost.apRate);row.field(detail?clock.binding:"Unknown");
    row.fields(s.pose.retiringPose,s.pose.pendingPose,s.pose.handoffReason);
    optional(s.pose.handoffDurationMs);
    row.fields(a.token.watchArmed,s.pose.weaponBusyReason,s.pose.handoffAuthorized);
    optional(v.heightDelta);optional(v.pathAngle);optional(v.sim3d);optional(v.wall3d);
    row.fields(r.unifiedWrite&&v.state==Pace::ADS,r.unifiedWrite&&v.state==Pace::Sprint);
    optional(detail?clock.damperReference:nanf32);
    idField(detail?clock.damperForm:0);
    optional(detail?ev.rawLocal:nanf32);
    optional(detail?ev.predictedX:nanf32);optional(detail?ev.predictedY:nanf32);
    optional(detail?ev.vectorError:nanf32);
    row.fields(detail?ev.confidence:"Unknown",detail?flag(ev.turn):"Unknown");
    row.fields(movementNames[s.movementPreset],s.revision,s.settingsEnabled,s.vanillaReference,
        s.tactical.active,s.tactical.remaining,s.tactical.cooldown,s.tactical.multiplier,
        s.tactical.blend,s.tactical.reason);
    // Filter direction is actor-local. The displacement ending here is
    // measured against the prior camera, not the consequence of THIS write.
    const float writtenBasis=s.slide.write?s.slide.basis(s.actor):s.actor;
    const bool command=detail&&r.seen&&r.after>0&&std::isfinite(r.local)&&std::isfinite(writtenBasis);
    const auto output=axis(command?writtenBasis+r.local:0);
    optional(command?r.after*output.x:nanf32);
    optional(command?r.after*output.y:nanf32);
    const bool mapped=command&&s.move.dir!=None&&std::isfinite(s.move.angle);
    const auto offset=mapped?wrap(writtenBasis+r.local-s.move.angle):nanf32;
    optional(mapped?std::cos(offset):nanf32);
    optional(mapped?offset*180/pi:nanf32);
    optional(detail&&std::isfinite(trace.error)&&trace.horizontal>0?
             std::cos(trace.error*pi/180):nanf32);
    const auto& trial=s.slide;
    const char* noSession=!std::strcmp(trial.state,"RecoveryPending")?"RecoveryPending":
        trial.mask==1&&!std::strcmp(trial.state,"BindingLost")?"BindingLost":"Idle";
    constexpr auto unavailable="NOT_AVAILABLE";
    auto measure=[&](double n){if(std::isfinite(n))row.field(n);else row.field(unavailable);};
    auto observed=[&](int n){if(n>=0)row.field(n);else row.field(unavailable);};
    auto inputFields=[&](){
        if(trial.monitored)row.fields(trial.vk,trial.foreground,trial.down,trial.keyEdge,trial.nativeEdge,
                                     trial.input,trial.waiting);
        else {for(int i=0;i<6;++i)row.field("");row.field("NOT_AVAILABLE");}
        const bool trialOn=trial.id&&trial.trace;
        const bool combat=trial.monitored&&(trialOn||trial.combatSession);
        const auto phase=trial.lower&&trial.mask==1&&(!std::strcmp(trial.cancel,"duration")||
            (trial.exitWeight>0&&trial.exitWeight<1))?"ExitBlend":trial.state;
        row.field(trialOn?phase:noSession);
        if(trialOn){
            row.field(trial.dispatch&&!trial.off);
            observed(trial.sent&&!trial.off?trial.accepted:-1);
            row.fields(trial.graphEnter,trial.graphExit);
        }else row.fields("","","","");
        measure(trial.animationElapsed);measure(trial.physicalElapsed);measure(trial.deltaMs);
        measure(trial.entryWeight);measure(trial.exitWeight);
        measure(u.pelvisZ);measure(u.pelvis);measure(u.spine1);
        row.field(unavailable);measure(u.weapon);row.fields(unavailable,unavailable);
        if(trial.feedbackTrace&&trial.audioSession){
            row.fields(bool(trial.audioStarted&1),bool(trial.audioActive&2),trial.frictionVolume,
                       bool(trial.audioStarted&4),bool(trial.audioStarted&8),unavailable,
                       trial.created-trial.released,trial.suppressed,trial.audioSession,trial.audioRequest,
                       trial.audioStarted,trial.audioFailed,trial.created,trial.released,
                       trial.available,trial.audioReason);
        }else for(int i=0;i<16;++i)row.field("");
        observed(combat?int(trial.mask==1&&s.gun==4):-1);
        observed(trial.ammoBefore>=0&&trial.ammoAfter>=0?std::max(0,trial.ammoAfter-trial.ammoBefore):-1);
        row.fields(trial.resume,trial.combatSession?trial.combatSession:trial.id);
        observed(trial.ammoReserve);if(trial.ammoForm)row.field(trial.ammoForm);else row.field(unavailable);
        row.fields(trial.contact,trial.watchOverlap);
        measure(u.upperArm);measure(u.forearm);measure(u.hand);
        measure(u.spineZ);measure(u.chestZ);
        if(trialOn&&trial.lower&&trial.entryMs){
            measure(trial.entryCommand);measure(trial.entryClockMs);
            row.fields(trial.entryMs,trial.inertial?"Inertial":SlideEntry::label(trial.entryCurve),trial.entryWrite);
            measure(trial.entryRead);measure(trial.entryPrior);row.field(trial.anticipationMs);
            measure(trial.entryTarget);measure(trial.entryFade);measure(trial.entryFadeRead);
            row.fields(trial.entryArmed,trial.entryResult);
            row.fields(trial.glideMs,trial.exitMs,trial.totalMs);
            measure(trial.clipRate);measure(trial.clipRateRead);measure(trial.timerRead);
            row.field(trial.poseStage);measure(trial.riseTarget);
            measure(trial.rising?trial.entryRead:nanf32);
            row.field(trial.rising?trial.entryResult:unavailable);
            measure(trial.clearFadeRead);row.field(trial.clamped);
        }else{
            for(int i=0;i<24;++i)row.field("");
            row.field(unavailable);
        }
        if(trial.monitored)row.fields(trial.gate,trial.recheckMs,trial.authorized,trial.safeGround);
        else row.fields("","","",unavailable);
        if(trial.monitored&&trial.lower){
            row.fields(trial.trialMs,trial.windows,trial.nativeDistance);
            measure(trial.nativeError);row.field(trial.trialReason);
        }else row.fields("","","","",unavailable);
        measure(trial.requestWallMs);measure(trial.requestSimMs);
        row.fields(trial.cleanupID,trial.cleanup,trial.deferredSprint);
        observed(trial.actorBlockFlags);
        measure(trial.pollOffsetMs);measure(trial.eventOffsetMs);measure(trial.writeOffsetMs);
    };
    if(!trial.id||!trial.trace){
        row.fields(0,noSession,trial.monitored?trial.mode:"");
        for(int i=3;i<41;++i){
            if(trial.monitored&&i==28)observed(trial.ammoBefore);
            else if(trial.monitored&&i==29)observed(trial.ammoAfter);
            else if(trial.combatSession&&i==26)row.field(s.e4.primary);
            else if(trial.combatSession&&i==31)row.field(s.gun==6||s.gun==8);
            else row.field("");
        }
        if(trial.monitored&&trial.mask>=0)row.field(trial.mask);else row.field("NOT_AVAILABLE");
        row.field("");
        if(trial.monitored)row.field(trial.proof);else row.field("");
        row.field("NOT_AVAILABLE");
        inputFields();
        return;
    }
    row.fields(trial.id,trial.state,trial.mode);
    measure(trial.stamp);observed(trial.eligible);row.fields(trial.reject,trial.dir);
    measure(trial.entryAngle);measure(trial.actualAngle);measure(trial.error);measure(trial.entrySpeed);
    measure(trial.requested);measure(trial.actual);measure(trial.distance);measure(trial.elapsed);
    measure(trial.progress);row.field(trial.sent);observed(trial.accepted);observed(trial.idle);
    observed(s.e4.driven>=0?s.e4.driven:s.graphDriven);
    row.fields(unavailable,trial.owner,trial.animation,trial.apOwner);
    measure(trial.apBefore);measure(trial.debit>0?s.e4.debitAfter:s.ap);
    row.fields(trial.fire,unavailable);observed(trial.ammoBefore);observed(trial.ammoAfter);
    observed(trial.actualShot);observed(s.weapon==3?int(s.gun==6||s.gun==8):-1);observed(trial.collision);
    row.fields(trial.cancel,trial.recovery,trial.exit,trial.watchdog);
    measure(trial.shadowSpeed);measure(trial.shadowDistance);
    row.fields(trial.write,trial.debit);observed(trial.mask);row.fields(trial.off,trial.proof);
    measure(trial.targetDistance);
    inputFields();
}

void timestamp(char (&text)[32]) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    sprintf_s(text, "%04d-%02d-%02dT%02d:%02d:%02d.%03d",
              now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
}

bool valid(Position pos) {
    return std::isfinite(pos.x) && std::isfinite(pos.y) && std::isfinite(pos.z);
}
const char* state(const Snapshot& s, const Result& r) {
    if (r.applied) return r.virt ? "VirtualSprint" : "OmniSprinting";
    if (s.stop != Stop::ok) return "Suspended";
    if (s.vanilla) return "VanillaSprint";
    if (s.move.dir == None) return "Idle";
    return s.run ? "Running" : "Walking";
}
const char* failure(const Decision& d, const Result& r, Backend backend) {
    if (std::strcmp(r.failure, "none")) return r.failure;
    if (std::strcmp(d.failure, "none")) return d.failure;
    if (d.extend && backend==Backend::BackTable && !r.tableSeen) return "tableCallbackMissing";
    if (r.applied && backend==Backend::BackRequest && !r.seen) return "finalFilterMissing";
    if (d.extend && !r.seen && !r.applied) return "movementCallbackMissing";
    if(std::strcmp(r.cancel,"none"))return r.cancel;
    if (d.extend && !r.applied) return "notApplied";
    return "none";
}
}

// Event histories are copied on the game thread. Only complete batches are
// serialized, no game pointer is dereferenced from the delayed records.
void Recorder::enqueue(const Event& event){
    if(!transitions)return;
    batch[queued++]=event;
    // Amortize the large transition schema without a 96-row formatting spike.
    if(queued==batch.size())drain(false);
}
void Recorder::drain(bool force){
    if(!transitions)return;
    if(!queued){
        if(force&&std::fflush(transitions))log("Transition CSV flush failed");
        return;
    }
    size_t used=0;
    auto send=[&](){
        const bool ok=std::fwrite(bytes,1,used,transitions)==used;
        used=0;return ok;
    };
    bool ok=true;
    for(unsigned i=0;i<queued&&ok;++i){
        const auto& e=batch[i];
        const auto& s=e.s;
        const auto& r=e.r;
        char stamp[32],written[32],form[16];eventStamp(s.capturedAt,stamp);eventStamp(r.writtenAt,written);
        sprintf_s(form,"%08X",s.form);
        Line row;
        row.fields(session,"1.0.1.0",stamp,s.time*1000,s.frame,e.epoch,e.segment,
                   s.camera==8?"3P":s.camera==0?"1P":"Other",s.ground,s.weapon,form,s.gun,
                   labels[s.move.dir],labels[e.previous],s.sprint,s.vanilla,s.run,s.buttons,
                   stops[int(s.stop)],s.guard,s.external!=Yield::none||s.stop==Stop::external,
                   r.applied?"E2":s.vanilla?"Vanilla":"None",r.seen,r.applied,e.writes,
                   r.controllerSpeed,r.before,e.target,r.applied?r.after:nanf32,s.pos.x,s.pos.y,s.pos.z,
                   s.yaw,s.actor,s.forward,s.right);
        Decision d;d.target=e.target;
        dynamicsFields(row,cfg,s,r,d);
        row.fields(written,s.cameraPitch,s.ap,s.requested,s.resumeAttempt,s.toggled,
                   e.trace.yawDelta,s.vanilla||(r.applied&&s.sprint),s.camera,
                   s.e4.sprinting<0?"Unknown":s.e4.sprinting?"1":"0");
        forwardFields(row,s,r,e.trace);
        if(row.overflow){ok=false;break;}
        *row.cursor++='\n';
        const auto size=size_t(row.cursor-row.data);
        if(used+size>sizeof(bytes)&&!send()){ok=false;break;}
        std::memcpy(bytes+used,row.data,size);
        used+=size;
    }
    const auto latest=batch[queued-1].s.time;
    const bool checkpoint=force||latest<lastDrain||latest-lastDrain>=.35;
    if(checkpoint)lastDrain=latest;
    queued=0;
    if(!ok||!send()||(checkpoint&&std::fflush(transitions))){
        std::fclose(transitions);transitions=nullptr;
        log("Transition CSV disabled after write failure");
    }
}
void Recorder::collect(const Snapshot& s,const Decision& d,const Result& r,Counts counts){
    std::lock_guard guard(csvMutex);
    if(!transitions)return;
    const auto& priorEvent=history[(head+history.size()-1)%history.size()];
    const auto& a=priorEvent.s;
    const bool have=a.frame&&a.frame+1==s.frame&&priorEvent.epoch==epochId;
    const bool edge=!have||(s.slide.monitored&&(s.slide.keyEdge||s.slide.nativeEdge))||
        ((s.slide.id||s.slide.combatSession)&&cfg.slide.high&&cfg.slide.trace)||(s.speed.trace&&s.move.dir!=None)||s.godMode!=a.godMode||s.sector.virtualPose||s.pose.graph==48||s.pose.cellId!=a.pose.cellId||s.pose.graphKey!=a.pose.graphKey||
        s.pose.actorId!=a.pose.actorId||s.pose.exhausted!=a.pose.exhausted||s.pose.request||s.pose.graph!=a.pose.graph||s.e4.token.id||s.charge>0||s.e4.apVerifiedFrame||s.debit>0||s.e4.attempt||s.e4.queued||
        s.e4.transition==1||s.e4.failed||s.e4.enter||s.e4.exit||s.e4.resumeRequest||s.e4.primary!=a.e4.primary||
        s.secondaryHeld!=a.secondaryHeld||s.gun!=a.gun||s.e4.sync!=a.e4.sync||a.move.dir!=s.move.dir||s.sprint!=a.sprint||s.vanilla!=a.vanilla||
        s.stop!=a.stop||s.sneakEdge||s.jumpEdge||s.resumeAttempt||s.weapon!=a.weapon||
        s.form!=a.form||a.camera!=s.camera||s.external!=a.external||r.applied!=priorEvent.r.applied||
        (s.buttons&256)!=(a.buttons&256);
    Event sample{s,r,d.target,counts.write,epochId,segment,have?a.move.dir:None,trace};
    if(edge){
        for(unsigned n=buffered;n;n--){
            const auto& pre=history[(head+history.size()-n)%history.size()];
            if(s.time-pre.s.time<=.26)enqueue(pre);
        }
        buffered=0;
        through=s.time+1.;
    }
    if(s.time<=through)enqueue(sample);
    else buffered=std::min(buffered+1,unsigned(history.size()));
    history[head]=sample;head=(head+1)%unsigned(history.size());
    if(queued&&(s.time-lastDrain>=.35||s.time>through))drain();
}

// Buffers and OVERLAPPED records have the same lifetime. No DLL callbacks
// run in worker threads, and normal submissions only poll outstanding I/O.
// File offsets are reserved on submission so completed pages cannot reorder.
struct Recorder::Journal {
    struct Page {
        OVERLAPPED op{};
        char data[128*1024];
        DWORD used=0;
        bool pending=false;
    } pages[12];
    HANDLE file=INVALID_HANDLE_VALUE;
    uint64_t offset=0;
    unsigned next=0,ioErrors=0;
    bool open(const wchar_t* dir,const char* session){
        wchar_t path[MAX_PATH]{};
        if(_snwprintf_s(path,_TRUNCATE,L"%ls\\WOF-%hs.log",dir,session)<0)return false;
        for(auto& page:pages)if(!(page.op.hEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr)))return false;
        file=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,
                         FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OVERLAPPED,nullptr);
        return file!=INVALID_HANDLE_VALUE;
    }
    bool reclaim(Page& p,bool wait){
        if(!p.pending)return true;
        DWORD done=0;
        const bool ok=GetOverlappedResult(file,&p.op,&done,wait)!=FALSE;
        if(!ok&&GetLastError()==ERROR_IO_INCOMPLETE)return false;
        if(!ok||done!=p.used)++ioErrors;
        p.pending=false;p.used=0;
        return true;
    }
    void submit(){
        auto& p=pages[next];
        if(!p.used||p.pending)return;
        const HANDLE event=p.op.hEvent;
        ResetEvent(event);
        p.op={};p.op.hEvent=event;p.op.Offset=DWORD(offset);p.op.OffsetHigh=DWORD(offset>>32);
        if(!WriteFile(file,p.data,p.used,nullptr,&p.op)&&GetLastError()!=ERROR_IO_PENDING){
            ++ioErrors;p.used=0;return;
        }
        offset+=p.used;p.pending=true;next=(next+1)%unsigned(std::size(pages));
    }
    bool append(const char* data,size_t n){
        if(n>sizeof(pages[0].data)||!reclaim(pages[next],false))return false;
        if(n+pages[next].used>sizeof(pages[0].data))submit();
        auto& p=pages[next];
        if(!reclaim(p,false))return false;
        std::memcpy(p.data+p.used,data,n);p.used+=DWORD(n);
        return true;
    }
    void finish(){
        submit();
        for(auto& p:pages)reclaim(p,true);
    }
    ~Journal(){
        if(file!=INVALID_HANDLE_VALUE){finish();CloseHandle(file);}
        for(auto& p:pages)if(p.op.hEvent)CloseHandle(p.op.hEvent);
    }
};

Recorder::~Recorder() {
    if(transitions){drain();if(transitions)std::fclose(transitions);}
    if (csv) std::fclose(csv);
    if (journal) {drainCost();delete journal;}
}

bool Recorder::open(const Settings& settings) {
    cfg=settings;
    if (!settings.log && !settings.csv) return true;
    wchar_t docs[MAX_PATH]{}, dir[MAX_PATH]{};
    if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, docs) != S_OK ||
        _snwprintf_s(dir, _TRUNCATE, L"%ls\\My Games\\Fallout4\\F4SE\\WOF", docs) < 0) return false;
    int result = SHCreateDirectoryExW(nullptr, dir, nullptr);
    if (result != ERROR_SUCCESS && result != ERROR_ALREADY_EXISTS && result != ERROR_FILE_EXISTS) return false;
    return openFiles(settings, dir);
}

bool Recorder::openFiles(const Settings& settings, const wchar_t* dir) {
    if (journal || csv) return false;
    cfg = settings;
    SYSTEMTIME now{};
    GetLocalTime(&now);
    sprintf_s(session, "%04d%02d%02d-%02d%02d%02d-%03d-%lu", now.wYear, now.wMonth, now.wDay,
              now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, GetCurrentProcessId());
    auto create = [&](const wchar_t* ext, std::FILE** out) {
        wchar_t path[MAX_PATH]{};
        if (_snwprintf_s(path, _TRUNCATE, L"%ls\\WOF-%hs.%ls", dir, session, ext) < 0) return false;
        *out = _wfsopen(path, L"wbx", _SH_DENYWR);
        // Request CRT-owned storage before the first operation on the stream.
        // Failure leaves the default buffer usable. fclose owns the lifetime.
        if(*out)std::setvbuf(*out,nullptr,_IOFBF,65536);
        return *out!=nullptr;
    };
    if(cfg.log){
        journal=new(std::nothrow) Journal;
        if(!journal||!journal->open(dir,session)){delete journal;journal=nullptr;return false;}
    }
    if (cfg.csv && (!create(L"csv", &csv) || std::fputs(header,csv)==EOF||std::fputs(motionHeader,csv)==EOF||
        std::fputs(measurementHeader,csv)==EOF||std::fputs(forwardHeader,csv)==EOF||
        std::fputc('\n',csv)==EOF||std::fflush(csv))) {
        log("CSV open failed");
        if (csv) { std::fclose(csv); csv = nullptr; }
        return journal!=nullptr;
    }
    if(csv&&cfg.transitions&&cfg.mode==Backend::E2&&(!create(L"transitions.csv",&transitions)||
        std::fputs(eventHeader,transitions)==EOF||std::fputs(motionHeader,transitions)==EOF||
        std::fputs(",writeTimestamp,pitch,ap,request,resumeAttempt,toggled,cameraYawDeltaDeg,effectiveSprint,cameraId,graphSprint",transitions)==EOF||
        std::fputs(forwardHeader,transitions)==EOF||std::fputc('\n',transitions)==EOF||std::fflush(transitions))){
        if(transitions){std::fclose(transitions);transitions=nullptr;}
        log("Transition CSV open failed");
    }
    return true;
}

Recorder::PoseBatch& Recorder::beginPose(){
    auto& b=poseBatch;
    b.used=b.dropped=0;
    char stamp[32];timestamp(stamp);
    b.prefixSize=size_t(sprintf_s(b.prefix,"%s [%s] ",stamp,session));
    return b;
}
namespace {
// Restricted to the pose schema. Unknown formats go through the CRT with
// untouched arguments. Destination excludes the final newline.
int poseLine(char* start,char* end,const char* fmt,va_list args){
    auto* p=start;
    auto append=[&](const char* data,size_t length){
        if(length>size_t(end-p))return false;
        std::memcpy(p,data,length);p+=length;
        return true;
    };
    auto number=[&](auto value,auto... options){
        auto result=std::to_chars(p,end,value,options...);
        p=result.ptr;
        return result.ec==std::errc{};
    };
    while(auto* flag=std::strchr(fmt,'%')){
        if(!append(fmt,size_t(flag-fmt)))return -1;
        fmt=flag+1;
        if(*fmt=='d'){
            if(!number(va_arg(args,int)))return -1;
        }else if(*fmt=='u'){
            if(!number(va_arg(args,unsigned)))return -1;
        }else if(*fmt=='s'){
            const char* s=va_arg(args,const char*);
            if(!s||!append(s,std::strlen(s)))return -1;
        }else if(*fmt=='.'&&fmt[1]>='0'&&fmt[1]<='9'&&fmt[2]=='f'){
            if(!number(va_arg(args,double),std::chars_format::fixed,fmt[1]-'0'))return -1;
            fmt+=2;
        }else if(std::strncmp(fmt,"llu",3)==0){
            if(!number(va_arg(args,unsigned long long)))return -1;
            fmt+=2;
        }else if(std::strncmp(fmt,"08X",3)==0){
            if(end-p<8)return -1;
            const unsigned id=va_arg(args,unsigned);
            for(int shift=28;shift>=0;shift-=4)*p++="0123456789ABCDEF"[(id>>shift)&15];
            fmt+=2;
        }else return -1;
        ++fmt;
    }
    return append(fmt,std::strlen(fmt))?int(p-start):-1;
}
}
void Recorder::PoseBatch::log(const char* fmt,...){
    if(disabled)return;
    if(deferredStamp){
        char stamp[32];timestamp(stamp);
        prefixSize=size_t(sprintf_s(prefix,"%s [%s] ",stamp,deferredStamp));
        deferredStamp=nullptr;
    }
    if(prefixSize>=sizeof(prefix)||used+prefixSize+2>=sizeof(data)){++dropped;return;}
    auto* p=data+used;
    std::memcpy(p,prefix,prefixSize);
    const auto left=sizeof(data)-used-prefixSize;
    va_list args;
    va_start(args,fmt);
    int n=poseLine(p+prefixSize,data+sizeof(data)-1,fmt,args);
    va_end(args);
    if(n<0){
        va_start(args,fmt);
        n=std::vsnprintf(p+prefixSize,left,fmt,args);
        va_end(args);
    }
    if(n<0||size_t(n)>=left){++dropped;return;}
    used+=prefixSize+size_t(n);
    data[used++]='\n';
}
// Input callback and main-loop pose are different producers. Never share a
// scratch page between them. The journal receives bytes, no dangling strings.
Recorder::PoseBatch& Recorder::beginCamera(bool enabled){
    auto& b=cameraBatch;
    b.used=b.prefixSize=0;b.dropped=0;
    b.deferredStamp=session;b.disabled=!enabled;
    return b;
}
void Recorder::endCamera(){
    const auto& b=cameraBatch;
    if(!b.used&&!b.dropped)return;
    std::lock_guard guard(logMutex);
    lostPoseRows+=b.dropped;
    if(journal&&cfg.log){
        if(b.used&&!journal->append(b.data,b.used))
            lostPoseRows+=unsigned(std::count(b.data,b.data+b.used,'\n'));
        checkpointJournal(false);
    }
}
void Recorder::endPose(){
    const auto& b=poseBatch;
    std::lock_guard guard(logMutex);
    lostPoseRows+=b.dropped;
    if(journal&&cfg.log&&b.used&&!journal->append(b.data,b.used))
        lostPoseRows+=unsigned(std::count(b.data,b.data+b.used,'\n'));
}
// One record per 64 evaluated samples. A tenth of a microsecond per unit.
// Caller holds logMutex or owns shutdown. Journal I/O here is outside the timed region.
void Recorder::drainCost(){
    if(!costCount||!journal)return;
    char stamp[32],buf[2048];timestamp(stamp);
    char* cursor=buf;
    for(int i=0;i<costCount;++i){
        const auto& c=costs[i];
        for(unsigned v:{c.engine,c.diag,unsigned(c.emitted)}){
            cursor=std::to_chars(cursor,buf+sizeof(buf)-1,v).ptr;
            *cursor++=',';
        }
        cursor[-1]='|';
    }
    cursor[-1]='\0';
    char report[2304];
    const int n=sprintf_s(report,"%s [%s] E63Cost stage=%d trace=%d n=%d dropped=%u data=%s\n",
        stamp,session,costStage,costTrace,costCount,lostPoseRows+journal->ioErrors,buf);
    if(n<0||!journal->append(report,size_t(n)))++lostPoseRows;
    costCount=0;
}
void Recorder::poseCost(int stage,int detailMode,bool emitted,double engineUs,double diagUs,
                        uint64_t frame,int requestedStage){
    auto ticks=[](double v){return unsigned(std::clamp(std::isfinite(v)?v*10.+.5:0.,0.,99999999.));};
    std::lock_guard guard(logMutex);
    if(!journal||!cfg.log)return;
    // Combined with the existing cost lock. Keep the historical tags and
    // requested vs effective stage distinction for cross-version replay.
    if(emitted&&requestedStage>0){
        char stamp[32];timestamp(stamp);
        char report[256];
        const int n=sprintf_s(report,"%s [%s] E62Perf frame=%llu diagUs=%.3f stage=%d engineUs=%.3f\n",
                        stamp,session,frame,diagUs,requestedStage,engineUs);
        if(n<0||!journal->append(report,size_t(n)))++lostPoseRows;
        checkpointJournal(false);
    }
    if(stage!=costStage||detailMode!=costTrace)drainCost();
    costStage=stage;costTrace=detailMode;
    costs[costCount++]={ticks(engineUs),ticks(diagUs),emitted};
    if(costCount==64)drainCost();
}

// Called under logMutex. Explicit flush and shutdown also drain pending cost
// samples. Avoid flushing other streams or waiting for another writer thread.
void Recorder::checkpointJournal(bool immediate){
    const auto now=GetTickCount64();
    if(immediate||now>=nextJournalFlush){
        journal->submit();
        nextJournalFlush=now+125;
    }
}
void Recorder::log(const char* fmt, ...) {
    std::lock_guard guard(logMutex);
    if (!journal||!cfg.log) return;
    char stamp[32];
    timestamp(stamp);
    char buffer[2048];
    const auto prefix=sprintf_s(buffer,"%s [%s] ",stamp,session);
    va_list args;
    va_start(args, fmt);
    const int n=std::vsnprintf(buffer+prefix,sizeof(buffer)-prefix,fmt,args);
    va_end(args);
    if(n>=0&&size_t(n)<sizeof(buffer)-prefix){
        buffer[prefix+n]='\n';
        const size_t bytesWritten=size_t(prefix+n+1);
        if(!journal->append(buffer,bytesWritten))++lostPoseRows;
    }else{
        // Only rare long fault messages take this branch. Bound their size.
        if(n<0||n>100000){++lostPoseRows;return;}
        const auto len=size_t(prefix+n+1);
        auto large=std::unique_ptr<char[]>(new(std::nothrow) char[len]);
        if(!large){++lostPoseRows;return;}
        std::memcpy(large.get(),buffer,prefix);
        va_start(args,fmt);
        const int count=std::vsnprintf(large.get()+prefix,len-prefix,fmt,args);
        va_end(args);
        large[len-1]='\n';
        if(count!=n||!journal->append(large.get(),len))++lostPoseRows;
    }
    const std::string_view tag(fmt);
    checkpointJournal(tag.starts_with("Message=")||tag.starts_with("E64Proof")||
        tag.starts_with("E65Cycle")||tag.find("fail")!=tag.npos||tag.starts_with("L0 "));
}

void Recorder::configure(const Settings& options){
    flush();
    std::lock_guard guard(logMutex);
    cfg=options;
    buffered=head=0;through=-1;
    reset();
}

void Recorder::reset() {
    hudProbe=0;
    metrics={};++epochId;
    lastPoseSession=lastPoseRequest=correctionRequest=correctionGraph=0;
    previousCorrection=nanf32;correctionTime=-1;
    lastTick={};trace={};forwardEdge=nanf32;lastOwner="Unknown";
    linked = keyed = false;
    baseline = nanf32;
    trialDistance = trialTime = 0;
    // Preserve session IDs, sample throttling and the monotonic frame guard.
}
void Recorder::flush() {
    std::lock_guard guard(csvMutex);
    drain();
    if(csv&&std::fflush(csv))log("CSV flush failed");
    std::lock_guard logs(logMutex);
    drainCost();
    if(journal)journal->finish();
}

void Recorder::sample(const Snapshot& s, const Decision& d, const Result& r, unsigned zkPass,
                      Counts counts, void (*hud)(const char*)) {
    if ((!journal||!cfg.log) && (!csv||!cfg.csv) && !cfg.hud) return;
    if (!std::isfinite(s.time) || s.time < 0 ||
        (priorSegment && (s.frame <= prior.frame || s.time <= prior.time))) {
        reset();
        return;
    }
    const bool e2=cfg.mode==Backend::E2;
    const Key current{s.player,s.cell,s.form,s.camera,s.ground,s.weapon,s.gun,s.move.dir,s.stop,
                      s.external,s.sprint,s.vanilla,r.applied,r.virt,s.run,s.inCombat,
                      e2&&r.applied&&s.referenceCap>0,s.motion.phase};
    if (!keyed || key != current) {
        if (keyed && (s.player != key.player || s.cell != key.cell || s.form != key.form ||
                      s.weapon != key.weapon||(e2&&s.inCombat!=key.combat))) reset();
        if(e2&&s.stop!=Stop::ok)metrics.invalidate("context");
        key = current;
        keyed = true;
        ++segment;
    }
    if(e2&&cfg.csv){
        const auto& a=lastTick;
        const bool linkedTick=a.frame&&s.frame==a.frame+1&&s.time>a.time&&s.time-a.time<.12;
        trace={};
        if(a.frame&&s.frame==a.frame+1&&s.time>a.time)trace.frameMs=float(1000.*(s.time-a.time));
        if(!linkedTick||!s.sector.omniSession||s.sector.omniSession!=a.sector.omniSession||
           s.pose.graph!=48||s.pose.graphKey!=correctionGraph||s.pose.request!=correctionRequest)
            correctionTime=-1;
        if(std::isfinite(s.upper.leftTurn)&&s.pose.request&&s.pose.graphKey&&s.pose.graph==48){
            if(correctionTime>=0&&s.time>correctionTime&&s.time-correctionTime<.10)
                trace.correctionDelta=s.upper.leftTurn-previousCorrection;
            correctionTime=s.time;previousCorrection=s.upper.leftTurn;
            correctionGraph=s.pose.graphKey;correctionRequest=s.pose.request;
        }
        if(s.pose.entering&&s.pose.request&&s.sector.omniSession){
            if(lastPoseSession==s.sector.omniSession)
                trace.restart=lastPoseRequest==s.pose.request?"retry":
                    a.move.dir!=s.move.dir?"directionChange":"sameIntent";
            lastPoseSession=s.sector.omniSession;lastPoseRequest=s.pose.request;
        }
        if(linkedTick){
            trace.previous=lastOwner;trace.apBefore=a.ap;
            if(s.player&&a.player==s.player&&s.cell&&a.cell==s.cell&&s.time-a.time>=.001&&
               s.stop!=Stop::loading&&a.stop!=Stop::loading){
                trace.distance=std::hypot(s.pos.x-a.pos.x,s.pos.y-a.pos.y);
                trace.horizontal=float(trace.distance/(s.time-a.time));
                // Endpoints belong to the PREVIOUS packet. Never compare a
                // just-entered direction against the preceding direction's travel.
                if(a.camera==8&&s.camera==8&&trace.distance>.001f&&std::isfinite(trace.horizontal)&&
                   std::isfinite(a.yaw)){
                    const float radians=std::atan2(s.pos.x-a.pos.x,s.pos.y-a.pos.y);
                    const float relative=wrap(radians-a.yaw);
                    trace.angle=relative*180/pi;
                    trace.forward=std::cos(relative)*trace.horizontal;
                    trace.right=std::sin(relative)*trace.horizontal;
                    const auto requested=mappedDirection(a.buttons);
                    if(requested!=None&&requested==mappedDirection(s.buttons))
                        trace.error=std::abs(wrap(relative-float(requested)*pi/4))*180/pi;
                }
            }
            trace.cameraChanged=int(a.camera!=s.camera);
            trace.pitchDelta=(s.cameraPitch-a.cameraPitch)*180/pi;
            trace.yawDelta=wrap(s.yaw-a.yaw)*180/pi;
            const bool was=a.intent()&&a.move.dir==F,is=s.intent()&&s.move.dir==F;
            if(is!=was){
                forwardEdge=s.time;
                if(is)trace.entry=s.aimReturn?"resumeAim":s.resumeAttempt?"return":!a.sprint?
                    (a.move.dir==F?"pressMoving":"press"):"direction";
                else trace.exit=s.stop!=Stop::ok?stops[int(s.stop)]:!s.sprint?"released":
                    s.move.dir==None?"neutral":"direction";
            }
            trace.since=(s.time-forwardEdge)*1000;
        }else forwardEdge=nanf32;
        lastTick=s;lastOwner=movementOwner(s,r);
        if(cfg.transitions)collect(s,d,r,counts);
    }
    const bool release=e2&&metrics.held&&!s.sprint&&metrics.wasApplied;
    const auto& token=s.e4.token;
    const bool emit=s.pose.sent||s.pose.entering||s.pose.leaving||s.pose.transient||token.startRequest||token.stopRequest||token.confirmed||token.stopped||
        s.time>=nextSample||s.e4.enter||s.e4.exit||s.e4.resumeRequest||s.suppressed||s.sneakEdge||s.jumpEdge||s.requested||s.resumeAttempt||release;
    if(e2){
        metrics.input(s,r);
        // The sampling clock for the reference is independent of the CSV interval.
        if(emit||!metrics.pointSegment||s.time-metrics.point.time>=.05)
            metrics.sample(s,r,segment,!std::strcmp(failure(d,r,cfg.mode),"none"),cfg.collectBaseline);
    }
    if(!emit)return;
    nextSample = s.time + cfg.interval * .001;

    const double dt = s.time - prior.time;
    const bool timely=dt>0&&dt<=cfg.interval*.0025&&(!e2||(dt>=.005&&dt<=1.25));
    const bool continuous = linked && segment == priorSegment && timely;
    const bool observe = linked && timely &&
                         s.player && s.cell && valid(prior.pos) && valid(s.pos);
    double vx = nanf32, vy = nanf32, speed = nanf32, distance = nanf32;
    float actual = nanf32, error = nanf32;
    if (observe) {
        const double dx = double(s.pos.x) - prior.pos.x, dy = double(s.pos.y) - prior.pos.y;
        distance = std::hypot(dx, dy);
        vx = dx / dt;
        vy = dy / dt;
        speed = distance / dt;
        if (distance > 0) {
            const auto angle = static_cast<float>(std::atan2(dx, dy));
            actual = angle * (180.f/pi);
            if (prior.move.dir != None) error = std::abs(wrap(angle - prior.move.angle)) * (180.f/pi);
        }
    }
    const bool eligible = s.stop == Stop::ok && s.camera == 8 && s.ground == 1 &&
                          s.external == Yield::none && valid(s.pos);
    const char* why = failure(d,r,cfg.mode);
    const bool ok = std::strcmp(why,"none") == 0;
    int level = (r.seen||r.tableSeen||counts.player||counts.table)?1:0;
    if(level&&s.sprint&&(s.forward!=0||s.right!=0))level=2;
    if(level==2&&d.virt&&d.extend&&r.virt)level=3;
    if (r.applied) {
        level = 4;
        // This position precedes the current write. Only credit a previous write in
        // the same continuous segment, with resolved displacement along its request.
        const double noise = 4 * std::numeric_limits<float>::epsilon() *
                             std::max({1.f, std::abs(s.pos.x), std::abs(s.pos.y)});
        if (priorApplied && continuous && eligible && ok && distance > noise && error < 90.f)
            level = 5;
    }
    const auto& ref=metrics.reference;
    if(e2)baseline=ref.speed;
    else if (!continuous || !eligible || !observe || !ok || !s.vanilla || r.applied ||
        s.move.dir != F || !(error <= 5) || std::abs(wrap(s.yaw - trialYaw)) > pi/180 ||
        std::abs(s.pos.z - trialZ) > .25f) {
        trialStart = s.time;
        trialTime = trialDistance = 0;
        trialYaw = s.yaw;
        trialZ = s.pos.z;
    } else if (prior.time - trialStart >= .5) {
        trialTime += dt;
        trialDistance += distance;
        if (trialTime >= 2) baseline = static_cast<float>(trialDistance / trialTime);
    }
    const double ratio = baseline > 0 ? speed / baseline : nanf32;
    const char* mode = r.applied&&probe(cfg.mode)?names[int(cfg.mode)]:state(s,r);
    const char* owner=r.applied?names[int(cfg.mode)]:s.vanilla?"Vanilla":"None";
    const char* refWhy=e2?(ref.valid()?"none":ref.reason):"legacy";
    const double age=ref.valid()?s.time-ref.acceptedAt:nanf32;
    const auto& estimate=metrics.runtime;
    const auto& xyMotion=metrics.motion;
    const bool candidate=e2&&!std::strcmp(metrics.excluded,"none");
    if (journal && cfg.log && (level > loggedLevel || s.time>=nextPeriodic || (s.time >= nextMessage &&
        (loggedSegment != segment || loggedPass != zkPass)))) {
        log("L%d frame=%llu backend=%s state=%s camera=%d dir=%s sprint=%d vanilla=%d virtual=%d callback=%d applied=%d "
            "observed=%.3f baseline=%.3f ratio=%.3f reason=%s failure=%s guard=%s yield=%s zkPass=%u "
            "buttons=%X forward=%.2f right=%.2f weapon=%d gun=%d ground=%d controller=%.3f backCap=%.3f original=%.3f target=%.3f output=%.3f "
            "inputCalls=%llu filterCalls=%llu playerCalls=%llu writeCalls=%llu tableCalls=%llu wrongCalls=%llu staleCalls=%llu "
            "owner=%s baselineValid=%d baselineInvalidReason=%s baselineSamples=%d baselineAge=%.3f trial=%.3f "
            "stable=%.3f exclusion=%s xy100=%.2f xy250=%.2f xy500=%.2f restore=%s "
            "preset=%s phase=%s turn=%.1f planned=%.3f cancel=%s runtimeXY=%.2f confidence=%s strictXY=%.2f",
            level,s.frame,names[int(cfg.mode)],mode,s.camera,labels[s.move.dir],s.sprint,s.vanilla,r.virt,r.seen,
            r.applied,speed,baseline,ratio,stops[int(s.stop)],why,s.guard,yields[int(s.external)],zkPass,
            s.buttons,s.forward,s.right,s.weapon,s.gun,s.ground,r.controllerSpeed,s.backCap,r.before,d.target,r.applied?r.after:nanf32,
            counts.input,counts.filter,counts.player,counts.write,counts.table,counts.wrong,counts.stale,
            owner,baseline>0,refWhy,ref.acceptedSamples,age,ref.duration(),metrics.stable,metrics.excluded,
            metrics.rolling[0],metrics.rolling[1],metrics.rolling[2],metrics.restore,
            s.motion.enabled?presetNames[int(cfg.dynamics.preset)]:"Legacy",phaseNames[int(s.motion.phase)],
            s.motion.angle,r.planned,std::strcmp(r.cancel,"none")?r.cancel:s.motion.cancel,
            estimate.speed,estimate.confidence,baseline);
        loggedSegment = segment;
        loggedPass = zkPass;
        loggedLevel = std::max(loggedLevel,level);
        nextMessage = s.time + .25;
        nextPeriodic = s.time + 2;
    }
    const auto& slide=s.slide;
    const bool controlled=cfg.slide.selected()==SlideMode::WOFControlled;
    const bool probe=controlled&&slide.id&&slide.lower&&slide.mask==1&&!slide.proof&&
        !std::strcmp(slide.mode,"LowerBody")&&hudProbe!=slide.id;
    const bool renewed=controlled&&!std::strcmp(slide.gate,"revalidated");
    const bool slideNotice=slide.monitored&&slide.foreground&&
        (probe||renewed||!std::strcmp(slide.state,"Rejected")||!std::strcmp(slide.input,"nativeBusy")||
         (slide.reserve&&std::strcmp(slide.exit,"none"))||
         (slide.sent&&!slide.off&&!slide.lower));
    if(cfg.hud&&hud&&s.camera==8&&s.stop!=Stop::menu&&s.stop!=Stop::otherCamera&&
       s.stop!=Stop::loading&&(slideNotice||(!slide.reserve&&s.time>=nextHUD))){
        char msg[296]{};
        const char* reason=!ok?why:s.stop!=Stop::ok?
            (std::strcmp(s.guard,"none")?s.guard:stops[int(s.stop)]):r.applied?"write":"ready";
        if(e2){
            char xy[20]="--",reference[40]="WAITING",heading[20]="--";
            if(std::isfinite(speed))sprintf_s(xy,"%.1f",speed);
            if(continuous&&std::isfinite(error))sprintf_s(heading,"%.1f",error);
            if(ref.valid()&&std::isfinite(ratio))sprintf_s(reference,"%.1f %.1f%%",baseline,ratio*100);
            else if(!cfg.collectBaseline)strcpy_s(reference,"OFF");
            char approx[32]="WAITING";
            if(estimate.valid())sprintf_s(approx,"%.1f %s",estimate.speed,estimate.confidence);
            else if(!cfg.collectBaseline)strcpy_s(approx,"OFF");
            const char* animation=!std::strcmp(s.e4.fallback,"cameraEnabled")?" | Anim:camera ON":
                s.e4.entered==1?" | Anim:accepted":std::strcmp(s.e4.failure,"none")?" | Anim:error":"";
            const char* apNote=!std::strcmp(s.e4.apOwner,"bindingsUnavailable")?" | AP:OFF":
                s.debit>0?" | AP:paid":"";
            sprintf_s(msg,"WOF E8.0 %s r%u %s %s %s %s %s XY %s Est %s Strict %s Err %s %.2fs %s%s%s",
                      movementNames[s.movementPreset],s.revision,!s.settingsEnabled?"OFF":s.tactical.active?"TAC":"ON",
                      s.motion.enabled?presetNames[int(cfg.dynamics.preset)]:"Legacy",labels[s.move.dir],owner,
                      phaseNames[int(s.motion.phase)],xy,approx,reference,heading,metrics.stable,
                      candidate?(metrics.stable>=2?"REVIEW":"SAMPLING"):metrics.excluded,animation,apNote);
        }else sprintf_s(msg,"WOF E8.0 ON 3P %s %s Key%d V%d W%d G%d XY %.0f T %.0f F%llu WR%llu %s",
            names[int(cfg.mode)],labels[s.move.dir],s.sprint,s.vanilla,r.virt,s.gun,speed,d.target,
            counts.filter,counts.write,reason);
        if(e2&&s.revision&&hudRevision!=s.revision){
            char target[24]="engine",scale[24]="?";
            if(cfg.enabled&&cfg.speed.enabled&&cfg.speed.preset!=0)
                sprintf_s(target,"%.0f",cfg.speed.target[5]);
            if(std::isfinite(s.clock.scale))sprintf_s(scale,"%.3f",s.clock.scale);
            sprintf_s(msg,"WOF 1.0.1.0 r%u %s %s | Sprint %s | Tactical %s | 8-way %d Pose %d AP %d | MCM %d ZK %d Time %s",
                s.revision,s.settingsEnabled?"ON":"OFF",movementNames[s.movementPreset],target,
                cfg.tactical.enabled?"ON":"OFF",cfg.omnidirectional,cfg.poseMaster,cfg.apEnabled,
                cfg.mcm,s.zk&&cfg.zkGate,scale);
            hudRevision=s.revision;
        }
        if(slideNotice){
            if(probe){
                hudProbe=slide.id;
                sprintf_s(msg,"WOF slide check | Hold straight on flat ground OR release movement and sprint.");
            }else if(renewed||(controlled&&!std::strcmp(slide.exit,"preflightConfirmed"))){
                if(slide.vk=='C')sprintf_s(msg,"WOF slide READY | Sprint again + C (no crouch)");
                else sprintf_s(msg,"WOF slide READY | Sprint again + VK %d (no crouch)",slide.vk);
            }else if(!std::strcmp(slide.exit,"poseNotLowered")){
                if(controlled)sprintf_s(msg,"WOF | No low pose. Next forward slide key tests full-body IDLE.");
                else sprintf_s(msg,"WOF | Layer active without low pose. Motion blocked.");
            }else if(!std::strcmp(slide.exit,"poseNotSampled"))
                sprintf_s(msg,"WOF | Missing body samples. Motion blocked.");
            else if(!std::strcmp(slide.input,"nativeBusy"))
                sprintf_s(msg,"WOF slide | ZK busy. Sprint again without crouch.");
            else if(controlled&&!std::strcmp(slide.mode,"LowerBody")&&!std::strcmp(slide.exit,"duration"))
                sprintf_s(msg,"WOF slide check | %s. Retry and release all movement on entry.",slide.trialReason);
            else sprintf_s(msg,"WOF slide %s | %s | %s",slide.mode,slide.state,
                std::strcmp(slide.reject,"none")?slide.reject:slide.sent?
                (slide.accepted==1?"event accepted":"event rejected"):slide.exit);
        }
        hud(msg);
        nextHUD=s.time+(e2?1.25:2.5);
    }
    if (csv&&cfg.csv) {
        char stamp[32], form[16];
        timestamp(stamp);
        sprintf_s(form, "%08X", s.form);
        const char* camera = s.camera == 8 ? "3P" : (s.camera == 0 ? "1P" : "Other");
        const Vec axisApplied = r.applied&&cfg.mode!=Backend::BackTable ? axis(s.actor + r.local) : Vec{nanf32,nanf32};
        const float appliedSpeed = r.applied ? r.after : nanf32;
        Line row;
        const char* animation=s.graphDriven==1?"Driven":s.graphSprint==1?"GraphSprint":
            s.graphSprint==0?"GraphNonSprint":"unknown";
        row.fields(session,s.time*1000,s.frame,linked?prior.frame:0,camera,s.yaw,s.cameraPitch,s.actor,
                   s.forward,s.right,s.sprint,s.vanilla,mode,labels[s.move.dir],
                   s.move.unit.x*d.target,s.move.unit.y*d.target,axisApplied.x*appliedSpeed,
                   axisApplied.y*appliedSpeed,s.pos.x,s.pos.y,s.pos.z,vx,vy,speed,actual,error,baseline,
                   ratio,s.ap,s.ground,s.weapon,animation,s.zk,s.external != Yield::none||s.stop==Stop::external,
                   stops[int(s.stop)],names[int(cfg.mode)],why,level,cfg.interval,segment);
        row.fields(r.virt && r.applied,s.vanilla || (r.virt && r.applied) || (e2&&r.applied&&s.sprint),r.before,
                   d.target,appliedSpeed,cfg.experiment,s.gun,form,stamp,"1.0.1.0","1.11.240.0",s.camera,
                   s.flags,s.actions,s.threshold,s.charge,s.debit,s.requested,yields[int(s.external)],
                   r.gate,zkPass,s.cap,s.dt,s.run,s.toggled,r.seen,linked && priorApplied,d.blend,
                   r.seen?r.local:nanf32,"thirdPersonQuat",s.graphSprint,s.graphPosture,
                   s.graphLocomotion,s.graphDriven,s.pitch,s.sneakEdge,s.jumpEdge,
                   s.inCombat,s.gameDt,s.referenceCap,s.referenceDrain,counts.input,counts.filter,counts.player,
                   counts.write,counts.table,counts.wrong,counts.stale,s.guard,s.buttons,s.context,s.backCap,
                   r.filterSpeed,r.previousSpeed,r.tableSeen,d.extend,s.backReference,r.controllerSpeed);
        const bool overlap=e2&&!r.applied&&e2Direction(s,cfg)&&
                           (s.vanilla||!std::strcmp(why,"sprintChanged"));
        const Vec facing=axis(prior.yaw);
        row.fields(owner,overlap,
                   e2?(cfg.forwardDiagonals?"AB":"A"):"none",s.vanilla?"vanilla":r.source,
                   vx*facing.x+vy*facing.y,vx*facing.y-vy*facing.x,s.resumeAttempt);
        row.fields(epochId,labels[metrics.previous],s.move.dir==None?nanf32:s.move.angle*180/pi,
                   e2?metrics.changed*1000:nanf32,e2?s.time-metrics.changed:nanf32,
                   observe?wrap(s.yaw-prior.yaw)*180/pi:nanf32,observe?wrap(s.actor-prior.actor)*180/pi:nanf32,
                   metrics.rolling[0],metrics.rolling[1],metrics.rolling[2],metrics.mixed,
                   baseline>0,baseline,ref.acceptedSamples,ref.valid()?2.:0.,ref.valid()?form:"Unknown",
                   ref.valid()?"vanillaXYMedian8x250ms":e2?"Unavailable":"legacy",refWhy,age,
                   ref.samples,ref.duration(),ref.reason,metrics.stableId,metrics.stable,
                   !e2||!eligible||s.move.dir==None?"Unknown":s.time-metrics.origin<.5?"settling":"postSettle",
                   !e2?"Unknown":s.time-metrics.changed<.5?"entry":"held",
                   "Unknown","Unknown",metrics.restore,candidate?"eligible":"excluded",
                   e2?metrics.excluded:"legacy",r.speedMultiplier,r.applied,
                   s.aimReturn?"aim":s.resumeAttempt?"direction":"none",observe?dt:nanf32,metrics.mask);
        dynamicsFields(row,cfg,s,r,d);
        const float inputLen=std::hypot(s.right,s.forward);
        row.fields(estimate.valid(),estimate.speed,estimate.confidence,ref.valid(),ref.speed,
                   estimate.count,estimate.duration,estimate.valid()?s.time-estimate.acceptedAt:nanf32,
                   estimate.reason,estimate.slope,estimate.yawRate,xyMotion.acceleration,xyMotion.forward,
                   xyMotion.right,xyMotion.ax,xyMotion.ay,xyMotion.turn,xyMotion.speed,xyMotion.reason,
                   s.motion.angle/180.f,inputLen>0?s.right/inputLen:0.f,inputLen>0?s.forward/inputLen:0.f);
        forwardFields(row,s,r,trace);
        std::lock_guard guard(csvMutex);
        if (!row.write(csv) || (s.time >= nextFlush && std::fflush(csv))) {
            log("CSV write failed at frame=%llu",s.frame);
            std::fclose(csv);
            csv = nullptr;
        }
        if (s.time >= nextFlush) nextFlush = s.time + 1;
    }
    linked = true;
    prior = s;
    priorSegment = segment;
    priorApplied = r.applied;
}
}
