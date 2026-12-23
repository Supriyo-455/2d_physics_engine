#ifndef CONFIG_H
#define CONFIG_H

#include "defines.h"

namespace EngineConfig
{
    inline constexpr const char* WindowTitle = "2D Physics Engine";
    inline constexpr int32 WindowWidth  = 1300;
    inline constexpr int32 WindowHeight = 1000;
	
    inline constexpr uint64 PermanentStorageSize    = (uint64)Megabytes(256);
    inline constexpr uint64 TransientStorageSize    = (uint64)Megabytes(64);
    inline constexpr uint32 RenderCommandBufferSize = (uint32)Megabytes(4);
	
    inline constexpr const char* FontPath = "assets/font/Consolas-Regular.ttf";
    inline constexpr int32 FontSize       = 20;
	
    inline constexpr int32 HudTextSize    = 24;
    inline constexpr real32 HudPosX       = 20.0f;
    inline constexpr real32 HudPosY       = 20.0f;
	
    inline constexpr int32 ProfilerFontSize          = 10;
    inline constexpr real32 ProfilerPosX             = 20.0f;
    inline constexpr real32 ProfilerLineSpacing      = 24.0f;
    inline constexpr real32 GameProfilerStartY       = 50.0f;
    inline constexpr real32 HostProfilerBottomOffset = 35.0f;
}

namespace PhysicsConfig
{
    inline constexpr uint32 MaxBodies              = 4096;
    inline constexpr uint32 MaxContactPairs        = 100000;
    inline constexpr uint32 MaxCollisionManifolds  = 100000;
    inline constexpr uint32 MaxContactPoints       = 100000;
	
    inline constexpr real32 ForceMultiplier = 10000.0f;
	
    // NOTE: Gravity unit - meter/sec^2
    inline constexpr real32 GravityX = 0.0f;
    inline constexpr real32 GravityY = 9.81f;
	
    // NOTE: Size unit - meter^2
    inline constexpr real32 MinBodySize = 0.01f * 0.01f;
    inline constexpr real32 MaxBodySize = 1000.0f * 1000.0f;
	
    // NOTE: Density unit - gm/cm^3
    inline constexpr real32 MinDensity = 0.5f;
    inline constexpr real32 MaxDensity = 21.4f;
	
    inline constexpr real32 DefaultStaticFriction  = 0.6f;
    inline constexpr real32 DefaultDynamicFriction = 0.4f;
	
    inline constexpr real32 RestingContactVelocityThreshold = 35.0f;
    inline constexpr real32 PenetrationSlop                 = 0.01f;
    inline constexpr real32 PenetrationCorrectionPercent    = 0.8f;
	
    inline constexpr real32 LinearDamping            = 0.02f;
    inline constexpr real32 AngularDamping           = 0.05f;
    inline constexpr real32 SleepLinearThreshold     = 3.0f;
    inline constexpr real32 SleepAngularThreshold    = 0.05f;
    inline constexpr real32 TimeToSleep              = 0.6f;
    inline constexpr real32 WakeLinearThreshold      = 5.0f;
    inline constexpr real32 WakePenetrationThreshold = 0.05f;
    inline constexpr real32 WakeAabbPadding          = 2.0f;
	
    inline constexpr real32 CullPaddingMargin               = 1000.0f;
}

namespace SolverConfig
{
    inline constexpr int DefaultMaxIterations     = 128;
    inline constexpr real32 MaxFrameDt            = 1.0f / 30.0f;
	
    inline constexpr int MinCollisionSubsteps     = 4;
    inline constexpr real32 TargetPixelsPerSubstep = 4.0f;
	
    inline constexpr uint32 MediumLoadBodyThreshold = 60;
    inline constexpr uint32 HighLoadBodyThreshold   = 150;
    inline constexpr int LowLoadMaxSubsteps         = 64;
    inline constexpr int MediumLoadMaxSubsteps      = 24;
    inline constexpr int HighLoadMaxSubsteps        = 8;
	
    inline constexpr int DefaultSolverIterations  = 8;
    inline constexpr int HighLoadSolverIterations = 4;
}

namespace CameraConfig
{
    inline constexpr real32 DefaultZoom    = 1.0f;
    inline constexpr real32 MinZoom        = 1.0f;
    inline constexpr real32 MaxZoom        = 10.0f;
    inline constexpr real32 ZoomStepFactor = 1.1f;
}

namespace SpawnConfig
{
    inline constexpr uint32 ResetRetainedBodyCount = 5;
	
    inline constexpr real32 SceneWidth       = (real32)EngineConfig::WindowWidth;
    inline constexpr real32 SceneHeight      = 800.0f;
    inline constexpr real32 PlatformPadding  = 20.0f;
    inline constexpr real32 PlatformDensity  = 0.5f;
    inline constexpr real32 FloorRestitution = 0.2f;
    inline constexpr real32 RampRestitution  = 0.5f;
	
    inline constexpr real32 FunnelCenterX            = (SceneWidth / 2.5f + SceneWidth / 1.5f) * 0.5f;
	
    inline constexpr real32 PropellerPosX            = FunnelCenterX;
    inline constexpr real32 PropellerPosY            = 370.0f;
    inline constexpr real32 PropellerWidth           = 150.0f;
    inline constexpr real32 PropellerHeight          = 16.0f;
    inline constexpr real32 PropellerRestitution     = 0.6f;
    inline constexpr real32 PropellerAngularVelocity = 3.0f;
	
    inline constexpr real32 LowerPropellerPosX            = FunnelCenterX;
    inline constexpr real32 LowerPropellerPosY            = 580.0f;
    inline constexpr real32 LowerPropellerWidth           = 100.0f;
    inline constexpr real32 LowerPropellerHeight          = 14.0f;
    inline constexpr real32 LowerPropellerRestitution     = 0.6f;
    inline constexpr real32 LowerPropellerAngularVelocity = -3.5f;
	
    inline constexpr real32 InitialCircleRadius      = 16.0f;
    inline constexpr real32 InitialCircleDensity     = 0.6f;
    inline constexpr real32 InitialCircleRestitution = 0.85f;
    inline constexpr real32 InitialCircleOffsetX     = -60.0f;
    inline constexpr real32 InitialCirclePosY        = 150.0f;
	
    inline constexpr real32 InitialBoxSize        = 32.0f;
    inline constexpr real32 InitialBoxDensity     = 0.6f;
    inline constexpr real32 InitialBoxRestitution = 0.60f;
    inline constexpr real32 InitialBoxOffsetX     = 60.0f;
    inline constexpr real32 InitialBoxPosY        = 120.0f;
	
    inline constexpr real32 CircleRadius      = 14.0f;
    inline constexpr real32 CircleDensity     = 0.6f;
    inline constexpr real32 CircleRestitution = 0.85f;
	
    inline constexpr real32 BoxWidth       = 28.0f;
    inline constexpr real32 BoxHeight      = 28.0f;
    inline constexpr real32 BoxDensity     = 0.8f;
    inline constexpr real32 BoxRestitution = 0.60f;
}

#endif // CONFIG_H
