#include "game.h"

#include "memory.cpp"
#include "transform_2d.cpp"
#include "physics_body_2d.cpp"
#include "collision_2d.cpp"
#include "camera.cpp"

internal void ExportAndRenderDebugRecords(game_memory* Memory, game_render_commands* RenderCommands);

vec4
GenerateDarkRandomColor()
{
	real32 R = 0.5f * RandomUnilateral();
	real32 G = 0.5f * RandomUnilateral();
	real32 B = 0.5f * RandomUnilateral();
	
	return vec(R, G, B, 1.0f);
}

void 
GenerateDarkRandomColors(vec4* ColorArray, int ArrayCount)
{
    for(int i=0; 
        i < ArrayCount; 
        i++)
    {
        ColorArray[i] = GenerateDarkRandomColor();
    }
}

// TODO: Possible way to optimize using SIMD, 128 iterations per 4 wide simd
void
UpdatePhysicsWorld2d(physics_world2D* World, real32 ElapsedTime, int Iterations)
{
    TIMED_BLOCK(PhysicsUpdateTotal);
	
	real32 ClampedDt = MIN(ElapsedTime, SolverConfig::MaxFrameDt);
	
	real32 MaxSpeed = 0.0f;
	for(uint32 i = 0; 
		i < World->BodyCount; 
		i++)
	{
		physics_body2D* B = &World->Bodies[i];
		bool32 IsRotatingStatic = B->IsStatic && !Equals(World->AngularVelocity[i], 0.0f);
		if((B->IsStatic && !IsRotatingStatic) || B->IsSleeping) 
			continue;
		
		real32 ApproxRadius = (B->Shape == CIRCLE) ? 
			B->Radius : MAX(B->Width, B->Height) * 0.5f;
		
		vec2 LinearVelocity = B->IsStatic ? vec(0.0f, 0.0f) : vec(World->VelX[i], World->VelY[i]);
		real32 Speed = Magnitude(LinearVelocity) + Abs(World->AngularVelocity[i]) * ApproxRadius;
		
		if(Speed > MaxSpeed) 
			MaxSpeed = Speed;
	}
	
	int AdaptiveCap = (World->BodyCount > SolverConfig::HighLoadBodyThreshold) ? SolverConfig::HighLoadMaxSubsteps :
	(World->BodyCount > SolverConfig::MediumLoadBodyThreshold) ? SolverConfig::MediumLoadMaxSubsteps :
	SolverConfig::LowLoadMaxSubsteps;
	int LoadCap = MAX(SolverConfig::MinCollisionSubsteps, MIN(Iterations, AdaptiveCap));
	int CollisionSubsteps = Clamp((int)((MaxSpeed * ClampedDt) / SolverConfig::TargetPixelsPerSubstep) + 1,
								  SolverConfig::MinCollisionSubsteps, LoadCap);
	int SolverIterations = (World->BodyCount > SolverConfig::HighLoadBodyThreshold) ? SolverConfig::HighLoadSolverIterations :
	SolverConfig::DefaultSolverIterations;
    
	real32 SubStepTime = ClampedDt / (real32)CollisionSubsteps;
	
	for(uint32 i = 0; 
		i < World->BodyCount; 
		i++)
	{
		World->Bodies[i].IsCollided = false;
	}
	
	for(int it = 0;
		it < CollisionSubsteps; 
		it++)
	{
		// NOTE: 4-wide SIMD movement / integration pass
		IntegratePhysicsWorld2dSIMD(World, SubStepTime);
		
		// NOTE: Mark awake dynamic bodies and rotating static bodies dirty for broadphase
		for(uint32 i = 0; 
			i < World->BodyCount; 
			i++)
		{
			physics_body2D* Body = &World->Bodies[i];
			if((!Body->IsStatic && !Body->IsSleeping) ||
			   (Body->IsStatic && !Equals(World->AngularVelocity[i], 0.0f)))
			{
				Body->TransformUpdateRequired = true;
				Body->AabbUpdateRequired = true;
			}
		}
		
		World->CollisionManifoldsCount = 0;
		World->ContactPairsCount = 0;
		World->ContactPointsCount = 0;
		
		CollisionResolutionBroadPhaseSIMD(World);
		CollisionResolutionNarrowPhase(World, SolverIterations);
	}
	
	UpdatePhysicsWorldSleepState(World, ClampedDt);
}

void
DeleteOutofReachPhysicsBodies(game_state* GameState)
{
	TIMED_FUNCTION;
	
	real32 PaddingMargin = PhysicsConfig::CullPaddingMargin;
	real32 MaxViewWidth = (real32)EngineConfig::WindowWidth / GameState->Camera.MinZoom;
	real32 MaxViewHeight = (real32)EngineConfig::WindowHeight / GameState->Camera.MinZoom;
	real32 BoundLeft = GameState->Camera.Position.x - (MaxViewWidth / 2.0f) - PaddingMargin;
	real32 BoundRight = GameState->Camera.Position.x + (MaxViewWidth / 2.0f) + PaddingMargin;
	real32 BoundTop = GameState->Camera.Position.y - (MaxViewHeight / 2.0f) - PaddingMargin;
	real32 BoundBottom = GameState->Camera.Position.y + (MaxViewHeight / 2.0f) + PaddingMargin;
	
	for(uint32 i = 0; 
		i < GameState->World->BodyCount;)
	{
		if(!GameState->World->Bodies[i].IsStatic)
		{
			AABB aabb = GetAABBFromPhysicsBodySIMD(GameState->World, i);
			if(aabb.Max.x < BoundLeft || aabb.Min.x > BoundRight || aabb.Max.y < BoundTop || aabb.Min.y > BoundBottom)
			{
				WakeConnectedSleepingBodies(GameState->World, i);
				
				// NOTE: Deleting the body at index i, by swapping it with last element,
				// and deleting the last index from memory occupied count.
				uint32 Last = GameState->World->BodyCount - 1;
				if(i != Last)
				{
					GameState->World->Bodies[i]          = GameState->World->Bodies[Last];
					GameState->World->PosX[i]            = GameState->World->PosX[Last];
					GameState->World->PosY[i]            = GameState->World->PosY[Last];
					GameState->World->VelX[i]            = GameState->World->VelX[Last];
					GameState->World->VelY[i]            = GameState->World->VelY[Last];
					GameState->World->ForceX[i]          = GameState->World->ForceX[Last];
					GameState->World->ForceY[i]          = GameState->World->ForceY[Last];
					GameState->World->InvMass[i]         = GameState->World->InvMass[Last];
					GameState->World->Angle[i]           = GameState->World->Angle[Last];
					GameState->World->AngularVelocity[i] = GameState->World->AngularVelocity[Last];
					GameState->World->Awake[i]           = GameState->World->Awake[Last];
					GameState->World->AabbMinX[i]        = GameState->World->AabbMinX[Last];
					GameState->World->AabbMinY[i]        = GameState->World->AabbMinY[Last];
					GameState->World->AabbMaxX[i]        = GameState->World->AabbMaxX[Last];
					GameState->World->AabbMaxY[i]        = GameState->World->AabbMaxY[Last];
					GameState->BodyColors[i]             = GameState->BodyColors[Last];
				}
				
				GameState->World->BodyCount -= 1;
				GameState->BodyColorsCount -= 1;
				continue;
			}
		}
		i++;
	} 
}

void
InitGameState(game_memory* Memory, game_state* GameState)
{
    if(!Memory->IsInitialized)
    {
        InitializeRandomNumbers();
        
        MemoryArenaInit(&GameState->WorldArena, 
                        (uint8*)Memory->PermanentStorage + sizeof(game_state),
                        Memory->PermanentStorageSize - sizeof(game_state));
        
        GameState->Camera = {};
        GameState->Camera.Zoom = CameraConfig::DefaultZoom;
        GameState->Camera.Width = (real32)EngineConfig::WindowWidth;
        GameState->Camera.Height = (real32)EngineConfig::WindowHeight;
        GameState->Camera.Position = vec((real32)EngineConfig::WindowWidth * 0.5f, (real32)EngineConfig::WindowHeight * 0.5f);
        GameState->Camera.MaxZoom = CameraConfig::MaxZoom;
        GameState->Camera.MinZoom = CameraConfig::MinZoom;
        GameState->HighlightActiveBodies = false;
        GameState->WireframeMode = false;
        
        GameState->BodyColors = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, vec4);
        GameState->BodyColorsCount = 0;
        
        GameState->World = PushStruct(&GameState->WorldArena, physics_world2D);
        GameState->World->Bodies = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, physics_body2D);
        GameState->World->BodyCount = 0;
        GameState->World->PosX = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->PosY = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->VelX = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->VelY = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->ForceX = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->ForceY = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->InvMass = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->Angle = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->AngularVelocity = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->Awake = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->AabbMinX = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->AabbMinY = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->AabbMaxX = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->AabbMaxY = PushArray(&GameState->WorldArena, PhysicsConfig::MaxBodies, real32);
        GameState->World->ContactPairs = PushArray(&GameState->WorldArena, PhysicsConfig::MaxContactPairs, contact_pair);
        GameState->World->ContactPairsCount = 0;
        GameState->World->ContactPoints = PushArray(&GameState->WorldArena, PhysicsConfig::MaxContactPoints, vec2);
        GameState->World->ContactPointsCount = 0;
        GameState->World->CollisionManifolds = PushArray(&GameState->WorldArena, PhysicsConfig::MaxCollisionManifolds, collision_manifold);
        GameState->World->CollisionManifoldsCount = 0;
        
        // NOTE: Spawn default platforms
        real32 ScreenWidth = SpawnConfig::SceneWidth;
        real32 ScreenHeight = SpawnConfig::SceneHeight;
        real32 Padding20 = SpawnConfig::PlatformPadding;
        
        CreateBoxPhysicsBody2D(GameState->World,
                               vec(ScreenWidth / 2.0f, ScreenHeight - 6.0f * Padding20),
                               ScreenWidth / 2.0f,
                               Padding20 + 1.0f,
                               SpawnConfig::PlatformDensity,
                               SpawnConfig::FloorRestitution,
                               true,
                               PI);
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        CreateBoxPhysicsBody2D(GameState->World,
                               vec(ScreenWidth / 2.5f, ScreenHeight / 2.0f),
                               ScreenWidth / 4.0f,
                               Padding20 + 1.0f,
                               SpawnConfig::PlatformDensity,
                               SpawnConfig::RampRestitution,
                               true,
                               PI / 4.0f);
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        CreateBoxPhysicsBody2D(GameState->World,
                               vec(ScreenWidth / 1.5f, ScreenHeight / 2.0f),
                               ScreenWidth / 4.0f,
                               Padding20 + 1.0f,
                               SpawnConfig::PlatformDensity,
                               SpawnConfig::RampRestitution,
                               true,
                               -PI / 4.0f);
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        uint32 PropellerIndex = CreateBoxPhysicsBody2D(GameState->World,
                                                       vec(SpawnConfig::PropellerPosX, SpawnConfig::PropellerPosY),
                                                       SpawnConfig::PropellerWidth,
                                                       SpawnConfig::PropellerHeight,
                                                       SpawnConfig::PlatformDensity,
                                                       SpawnConfig::PropellerRestitution,
                                                       true,
                                                       0.0f);
        GameState->World->AngularVelocity[PropellerIndex] = SpawnConfig::PropellerAngularVelocity;
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        uint32 LowerPropellerIndex = CreateBoxPhysicsBody2D(GameState->World,
                                                            vec(SpawnConfig::LowerPropellerPosX, SpawnConfig::LowerPropellerPosY),
                                                            SpawnConfig::LowerPropellerWidth,
                                                            SpawnConfig::LowerPropellerHeight,
                                                            SpawnConfig::PlatformDensity,
                                                            SpawnConfig::LowerPropellerRestitution,
                                                            true,
                                                            0.0f);
        GameState->World->AngularVelocity[LowerPropellerIndex] = SpawnConfig::LowerPropellerAngularVelocity;
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        // Spawn a couple of demo falling bodies
        CreateCirclePhysicsBody2D(GameState->World, 
                                  vec(ScreenWidth / 2.0f + SpawnConfig::InitialCircleOffsetX, SpawnConfig::InitialCirclePosY), 
                                  SpawnConfig::InitialCircleRadius,
                                  SpawnConfig::InitialCircleDensity,
                                  SpawnConfig::InitialCircleRestitution,
                                  false);
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        CreateBoxPhysicsBody2D(GameState->World, 
                               vec(ScreenWidth / 2.0f + SpawnConfig::InitialBoxOffsetX, SpawnConfig::InitialBoxPosY), 
                               SpawnConfig::InitialBoxSize,
                               SpawnConfig::InitialBoxSize,
                               SpawnConfig::InitialBoxDensity,
                               SpawnConfig::InitialBoxRestitution,
                               false);
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        Memory->IsInitialized = true;
    }
}

// TODO: Optimize this function?
void 
HandleInput(game_input* Input, game_state* GameState)
{
    if(Input->MouseButtons[1].EndedDown)
    {
        PanCamera(&GameState->Camera, Input->MouseRel.x, Input->MouseRel.y);
    }
    
    if(Input->MouseWheelDelta != 0)
    {
        ZoomCamera(&GameState->Camera, Input->MousePos.x, Input->MousePos.y, Input->MouseWheelDelta);
    }
    
    vec2 MouseWorldPos = GetRelativeWorldPosition(&GameState->Camera, Input->MousePos.x, Input->MousePos.y);
    
    if((WasPressed(Input->SpawnCircle) || WasPressed(Input->MouseButtons[0])) &&
       GameState->World->BodyCount < PhysicsConfig::MaxBodies)
    {
        CreateCirclePhysicsBody2D(GameState->World, MouseWorldPos,
                                  SpawnConfig::CircleRadius,
                                  SpawnConfig::CircleDensity,
                                  SpawnConfig::CircleRestitution,
                                  false);
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
    }
    
    if(WasPressed(Input->SpawnBox) && GameState->World->BodyCount < PhysicsConfig::MaxBodies)
    {
        CreateBoxPhysicsBody2D(GameState->World, MouseWorldPos,
                               SpawnConfig::BoxWidth,
                               SpawnConfig::BoxHeight,
                               SpawnConfig::BoxDensity,
                               SpawnConfig::BoxRestitution,
                               false);
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
    }
    
    if(WasPressed(Input->Reset))
    {
        GameState->World->BodyCount = SpawnConfig::ResetRetainedBodyCount;
        GameState->BodyColorsCount = SpawnConfig::ResetRetainedBodyCount;
    }
    
    if(WasPressed(Input->ToggleWireframe))
    {
        GameState->WireframeMode = !GameState->WireframeMode;
    }
    
    if(WasPressed(Input->HighlightActiveBodies))
    {
        GameState->HighlightActiveBodies = !GameState->HighlightActiveBodies;
    }
	
	if(WasPressed(Input->ChangeProfileMode))
	{
		if(GameState->ProfilerMode == NO_PROFILING)
		{
			GameState->ProfilerMode = HOST_PROFILE;
		}
		else if(GameState->ProfilerMode == HOST_PROFILE)
		{
			GameState->ProfilerMode = GAME_PROFILE;
		}
		else
		{
			GameState->ProfilerMode = NO_PROFILING;
		}
	}
}

extern "C" 
#ifdef _WIN32
__declspec(dllexport)
#else
__attribute__((visibility("default")))
#endif
GAME_UPDATE_AND_RENDER(GameUpdateAndRender)
{
    Assert(alignof(physics_body2D) >= 16);
	Assert(sizeof(physics_body2D) % 16 == 0);
	
	Assert(sizeof(game_state) <= Memory->PermanentStorageSize);
    game_state* GameState = (game_state*)Memory->PermanentStorage;
    
    InitGameState(Memory, GameState);
    
    HandleInput(Input, GameState);
    
	// TODO: Handle physics in a seperate thread?
    UpdatePhysicsWorld2d(GameState->World, Input->dtForFrame, SolverConfig::DefaultMaxIterations);
    DeleteOutofReachPhysicsBodies(GameState);
    
    PushClear(RenderCommands, vec(0.00f, 0.00f, 0.00f, 1.0f));
    
	// TODO: register render commands in separate thread?
    uint32 ActiveBodyCount = 0;
    for(uint32 i = 0; 
        i < GameState->World->BodyCount; 
        i++)
    {
        physics_body2D* Body = &GameState->World->Bodies[i];
        bool32 IsActiveBody = !Body->IsStatic && !Body->IsSleeping;
        if(IsActiveBody)
        {
            ActiveBodyCount++;
        }
        
        vec4 OutlineColor = WHITE;
        if(GameState->HighlightActiveBodies)
        {
            OutlineColor = IsActiveBody ? GREEN : GRAY;
        }
        
        if(Body->Shape == BOX)
        {
            UpdateTransformedVerticesSIMD(GameState->World, i);
            vec2 ScreenVerts[4];
            
			for(int v = 0; 
				v < 4; 
				v++)
            {
                vec2 Vert = vec(Body->TransformedX[v], Body->TransformedY[v]);
                ScreenVerts[v] = WorldToScreen(&GameState->Camera, Vert);
            }
            
			PushQuad(RenderCommands, ScreenVerts, GameState->BodyColors[i], OutlineColor, true);
        }
        else if(Body->Shape == CIRCLE)
        {
            vec2 Pos = vec(GameState->World->PosX[i], GameState->World->PosY[i]);
            vec2 ScreenPos = WorldToScreen(&GameState->Camera, Pos);
            real32 ScaledRadius = Body->Radius * GameState->Camera.Zoom;
            
			PushCircle(RenderCommands, ScreenPos, ScaledRadius, 
                       GameState->World->Angle[i], GameState->BodyColors[i], OutlineColor, true);
        }
    }
    
	temp_memory_arena TempArena = TempMemoryArenaBegin(&GameState->WorldArena);
    
	int BufferSize = 1024;
	char* Buffer = PushArray(TempArena.Arena, BufferSize, char);
    int FPS = (Input->dtForFrame > 0.0001f) ? (int)(1.0f / Input->dtForFrame) : 0;
    snprintf(Buffer, BufferSize, "FPS: %d | Bodies: %d | Active: %d | Zoom: %0.2f", 
             FPS, GameState->World->BodyCount, ActiveBodyCount, GameState->Camera.Zoom);
    PushText(RenderCommands, vec(EngineConfig::HudPosX, EngineConfig::HudPosY), Buffer, WHITE, EngineConfig::HudTextSize);
    
	TempMemoryArenaEnd(TempArena);
	
	Memory->ProfilerMode = GameState->ProfilerMode;
	
	if(Memory->ProfilerMode == GAME_PROFILE)
	{
		ExportAndRenderDebugRecords(Memory, RenderCommands);
	}
}

debug_record DebugRecordArray[__COUNTER__];

// TODO: Create a debug ui framework, or integrate Dear-Imgui
internal void
ExportAndRenderDebugRecords(game_memory* Memory, game_render_commands* RenderCommands)
{
	if(Memory->IsInitialized)
	{
		Assert(sizeof(game_state) <= Memory->PermanentStorageSize);
		game_state* GameState = (game_state*)Memory->PermanentStorage;
		
		Memory->DebugRecordCount = (uint32)ARRAY_COUNT(DebugRecordArray);
		Memory->DebugRecords     = DebugRecordArray;
		
		real32 DebugY = EngineConfig::GameProfilerStartY;
		for(uint32 RecordIndex = 0; RecordIndex < (uint32)ARRAY_COUNT(DebugRecordArray); ++RecordIndex)
		{
			debug_record* Record = DebugRecordArray + RecordIndex;
			if(Record->BlockName)
			{
				temp_memory_arena TempArena = TempMemoryArenaBegin(&GameState->WorldArena);
				
				int RecordBufferSize = 1024;
				char* RecordBuffer = PushArray(TempArena.Arena, RecordBufferSize, char);
				
				real32 MegaCycles = (real32)Record->CycleCount / (1000.0f * 1000.0f);
				uint32 CyclesPerHit = (Record->HitCount > 0) ? (uint32)(Record->CycleCount / Record->HitCount) : 0;
				
				snprintf(RecordBuffer, RecordBufferSize,
						 "%s: %.2f Mcy (%u hits, %u cy/hit)",
						 Record->BlockName, MegaCycles, Record->HitCount, CyclesPerHit);
				
				PushText(RenderCommands, vec(EngineConfig::ProfilerPosX, DebugY), RecordBuffer, YELLOW, EngineConfig::ProfilerFontSize);
				
				DebugY += EngineConfig::ProfilerLineSpacing;
				
				Record->CycleCount = 0;
				Record->HitCount = 0;
				
				TempMemoryArenaEnd(TempArena);
			}
		}
    }
}