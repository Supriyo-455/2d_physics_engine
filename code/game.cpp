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
    
	Iterations = Clamp(Iterations, World->MinIteration, World->MaxIteration);
	
	real32 SubStepTime = ElapsedTime / Iterations;
	
	for(int it = 0;
		it < Iterations; 
		it++)
	{
		// NOTE: Movement step
		for(uint32 i = 0; 
			i < World->BodyCount; 
			i++)
		{
			if(World->Bodies[i].IsStatic)
			{
				World->Bodies[i].Force = vec(0.0f, 0.0f);
				continue;
			}
			
			ApplyGravity(&World->Bodies[i],
						 World->Gravity, 
						 World->ForceMultiplier, 
						 SubStepTime);
			
			ApplyForce(&World->Bodies[i], SubStepTime);
			RotatePhysicsBody(&World->Bodies[i], SubStepTime);
			MovePhysicsBody(&World->Bodies[i], SubStepTime);
			
			// NOTE: Reset the force to zero
			World->Bodies[i].Force = vec(0.0f, 0.0f);
		}
		
		// NOTE: Reset collision state
		for(uint32 i = 0; 
			i < World->BodyCount; 
			i++)
		{
			World->Bodies[i].IsCollided = false;
		}
		
		
		World->CollisionManifoldsCount = 0;
		World->ContactPairsCount = 0;
		World->ContactPointsCount = 0;
		
		CollisionResolutionBroadPhaseSIMD(World);
		CollisionResolutionNarrowPhase(World);
	}
}

void
DeleteOutofReachPhysicsBodies(game_state* GameState)
{
	TIMED_FUNCTION;
	
	real32 PaddingMargin = 1000.0f;
	real32 MaxViewWidth = WINDOW_WIDTH / GameState->Camera.MinZoom;
	real32 MaxViewHeight = WINDOW_HEIGHT / GameState->Camera.MinZoom;
	real32 BoundLeft = GameState->Camera.Position.x - (MaxViewWidth / 2.0f) - PaddingMargin;
	real32 BoundRight = GameState->Camera.Position.x + (MaxViewWidth / 2.0f) + PaddingMargin;
	real32 BoundTop = GameState->Camera.Position.y - (MaxViewHeight / 2.0f) - PaddingMargin;
	real32 BoundBottom = GameState->Camera.Position.y + (MaxViewHeight / 2.0f) + PaddingMargin;
	
	for(uint32 i = 0; 
		i < GameState->World->BodyCount;)
	{
		if(!GameState->World->Bodies[i].IsStatic)
		{
			AABB aabb = GetAABBFromPhysicsBodySIMD(&GameState->World->Bodies[i]);
			if(aabb.Max.x < BoundLeft || aabb.Min.x > BoundRight || aabb.Max.y < BoundTop || aabb.Min.y > BoundBottom)
			{
				// NOTE: Deleting the body at index i, by swapping it with last element,
				// and deleting the last index from memory occupied count.
				uint32 Last = GameState->World->BodyCount - 1;
				if(i != Last)
				{
					GameState->World->Bodies[i]         = GameState->World->Bodies[Last];
					GameState->World->AabbMinX[i]       = GameState->World->AabbMinX[Last];
					GameState->World->AabbMinY[i]       = GameState->World->AabbMinY[Last];
					GameState->World->AabbMaxX[i]       = GameState->World->AabbMaxX[Last];
					GameState->World->AabbMaxY[i]       = GameState->World->AabbMaxY[Last];
					GameState->BodyColors[i]            = GameState->BodyColors[Last];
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
        GameState->Camera.Zoom = 1.0f;
        GameState->Camera.Width = (real32)WINDOW_WIDTH;
        GameState->Camera.Height = (real32)WINDOW_HEIGHT;
        GameState->Camera.Position = vec((real32)WINDOW_WIDTH * 0.5f, (real32)WINDOW_HEIGHT * 0.5f);
        GameState->Camera.MaxZoom = 10.0f;
        GameState->Camera.MinZoom = 1.0f;
        GameState->HighlightCollisions = false;
        GameState->WireframeMode = false;
        
        GameState->BodyColors = PushArray(&GameState->WorldArena, MAX_BODIES, vec4);
        GameState->BodyColorsCount = 0;
        
        GameState->World = PushStruct(&GameState->WorldArena, physics_world2D);
        GameState->World->Bodies = PushArray(&GameState->WorldArena, MAX_BODIES, physics_body2D);
        GameState->World->BodyCount = 0;
        GameState->World->AabbMinX = PushArray(&GameState->WorldArena, MAX_BODIES, real32);
        GameState->World->AabbMinY = PushArray(&GameState->WorldArena, MAX_BODIES, real32);
        GameState->World->AabbMaxX = PushArray(&GameState->WorldArena, MAX_BODIES, real32);
        GameState->World->AabbMaxY = PushArray(&GameState->WorldArena, MAX_BODIES, real32);
        GameState->World->ContactPairs = PushArray(&GameState->WorldArena, MAX_CONTACT_PAIRS, contact_pair);
        GameState->World->ContactPairsCount = 0;
        GameState->World->ContactPoints = PushArray(&GameState->WorldArena, MAX_CONTACT_POINTS, vec2);
        GameState->World->ContactPointsCount = 0;
        GameState->World->CollisionManifolds = PushArray(&GameState->WorldArena, MAX_COLLISION_MANIFOLDS, collision_manifold);
        GameState->World->CollisionManifoldsCount = 0;
        
        // NOTE: Spawn default platforms
        real32 ScreenWidth = 1300.0f;
        real32 ScreenHeight = 800.0f;
        real32 Padding20 = 20.0f;
        
        physics_body2D BottomPlatform = CreateBoxPhysicsBody2D(GameState->World,
                                                               vec(ScreenWidth / 2.0f, ScreenHeight - 6.0f * Padding20),
                                                               ScreenWidth / 2.0f,
                                                               Padding20 + 1.0f,
                                                               0.5f,
                                                               0.2f,
                                                               true);
        BottomPlatform.Angle = PI;
        GameState->World->Bodies[GameState->World->BodyCount++] = BottomPlatform;
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        physics_body2D LeftPaddle = CreateBoxPhysicsBody2D(GameState->World,
                                                           vec(ScreenWidth / 2.5f, ScreenHeight / 2.0f),
                                                           ScreenWidth / 4.0f,
                                                           Padding20 + 1.0f,
                                                           0.5f,
                                                           0.5f,
                                                           true);
        LeftPaddle.Angle = PI / 4.0f;
        GameState->World->Bodies[GameState->World->BodyCount++] = LeftPaddle;
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        physics_body2D RightPaddle = CreateBoxPhysicsBody2D(GameState->World,
                                                            vec(ScreenWidth / 1.5f, ScreenHeight / 2.0f),
                                                            ScreenWidth / 4.0f,
                                                            Padding20 + 1.0f,
                                                            0.5f,
                                                            0.5f,
                                                            true);
        RightPaddle.Angle = -PI / 4.0f;
        GameState->World->Bodies[GameState->World->BodyCount++] = RightPaddle;
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        // Spawn a couple of demo falling bodies
        physics_body2D DemoCircle = CreateCirclePhysicsBody2D(GameState->World, 
                                                              vec(ScreenWidth / 2.0f - 60.0f, 150.0f), 
                                                              16.0f, 0.6f, 0.85f, false);
        GameState->World->Bodies[GameState->World->BodyCount++] = DemoCircle;
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
        
        physics_body2D DemoBox = CreateBoxPhysicsBody2D(GameState->World, 
                                                        vec(ScreenWidth / 2.0f + 60.0f, 120.0f), 
                                                        32.0f, 32.0f, 0.6f, 0.60f, false);
        GameState->World->Bodies[GameState->World->BodyCount++] = DemoBox;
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
    
    if(WasPressed(Input->SpawnCircle) || WasPressed(Input->MouseButtons[0]))
    {
        physics_body2D Body = CreateCirclePhysicsBody2D(GameState->World, MouseWorldPos, 14.0f, 0.6f, 0.85f, false);
        GameState->World->Bodies[GameState->World->BodyCount++] = Body;
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
    }
    
    if(WasPressed(Input->SpawnBox))
    {
        physics_body2D Body = CreateBoxPhysicsBody2D(GameState->World, MouseWorldPos, 28.0f, 28.0f, 0.6f, 0.60f, false);
        GameState->World->Bodies[GameState->World->BodyCount++] = Body;
        GameState->BodyColors[GameState->BodyColorsCount++] = GenerateDarkRandomColor();
    }
    
    if(WasPressed(Input->Reset))
    {
        GameState->World->BodyCount = 3;
        GameState->BodyColorsCount = 3;
    }
    
    if(WasPressed(Input->ToggleWireframe))
    {
        GameState->WireframeMode = !GameState->WireframeMode;
    }
    
    if(WasPressed(Input->HighlightCollisions))
    {
        GameState->HighlightCollisions = !GameState->HighlightCollisions;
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
    UpdatePhysicsWorld2d(GameState->World, Input->dtForFrame, 128);
    DeleteOutofReachPhysicsBodies(GameState);
    
    PushClear(RenderCommands, vec(0.00f, 0.00f, 0.00f, 1.0f));
    
	// TODO: register render commands in separate thread?
    for(uint32 i = 0; 
        i < GameState->World->BodyCount; 
        i++)
    {
        physics_body2D* Body = &GameState->World->Bodies[i];
        
        vec4 OutlineColor = WHITE;
        if(GameState->HighlightCollisions && Body->IsCollided)
        {
            OutlineColor = RED;
        }
        
        if(Body->Shape == BOX)
        {
            UpdateTransformedVerticesSIMD(Body);
            vec2 ScreenVerts[4];
            for(int v = 0; v < 4; v++)
            {
                vec2 Vert = vec(Body->TransformedX[v], Body->TransformedY[v]);
                ScreenVerts[v] = WorldToScreen(&GameState->Camera, Vert);
            }
            PushQuad(RenderCommands, ScreenVerts, GameState->BodyColors[i], OutlineColor, true);
        }
        else if(Body->Shape == CIRCLE)
        {
            vec2 ScreenPos = WorldToScreen(&GameState->Camera, Body->Position);
            real32 ScaledRadius = Body->Radius * GameState->Camera.Zoom;
            PushCircle(RenderCommands, ScreenPos, ScaledRadius, 
                       Body->Angle, GameState->BodyColors[i], OutlineColor, true);
        }
    }
    
	temp_memory_arena TempArena = TempMemoryArenaBegin(&GameState->WorldArena);
    
	int BufferSize = 1024;
	char* Buffer = PushArray(TempArena.Arena, BufferSize, char);
    int FPS = (Input->dtForFrame > 0.0001f) ? (int)(1.0f / Input->dtForFrame) : 0;
    snprintf(Buffer, BufferSize, "FPS: %d | Bodies: %d | Zoom: %0.2f  [C/Click: Circle, B: Box, R: Reset]", 
             FPS, GameState->World->BodyCount, GameState->Camera.Zoom);
    PushText(RenderCommands, vec(20.0f, 20.0f), Buffer, WHITE, 24);
    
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
		
		real32 DebugY = 50.0f;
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
				
				PushText(RenderCommands, vec(20.0f, DebugY), RecordBuffer, YELLOW, 10);
				
				DebugY += 24.0f;
				
				Record->CycleCount = 0;
				Record->HitCount = 0;
				
				TempMemoryArenaEnd(TempArena);
			}
		}
    }
}