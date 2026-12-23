bool32
IsPhysicsBodyValid(physics_world2D* World, physics_body2D* Body)
{   
    if(RealLessThan(Body->Area, World->MinBodySize))
    {
        LOG_ERROR("Unable to initialize physics body with area, %0.2f; Where min-area allowed is %0.2f\n", Body->Area, World->MinBodySize);
        
        // NOTE: Empty body 
        return false;
    }
    
    if(RealGreaterThan(Body->Area, World->MaxBodySize))
    {
        LOG_ERROR("Unable to initialize physics body with area, %0.2f; Where max-area allowed is %0.2f\n", Body->Area, World->MaxBodySize);
        
        // NOTE: Empty body 
        return false;
    }
	
    if(RealLessThan(Body->Density, World->MinDensity))
    {
        LOG_ERROR("Unable to initialize physics body with density, %0.2f; Where min-density allowed is %0.2f\n", Body->Density, World->MinDensity);
        
        // NOTE: Empty body 
        return false;
    }
    
    if(RealGreaterThan(Body->Density, World->MaxDensity))
    {
        LOG_ERROR("Unable to initialize physics body with density, %0.2f; Where max-density allowed is %0.2f\n", Body->Density, World->MaxDensity);
        
        // NOTE: Empty body 
        return false;
    }
    
    return true;
}

uint32
CreateCirclePhysicsBody2D(physics_world2D* World, vec2 Position, real32 Radius, real32 Density, real32 Restitution = 0.0f, bool32 IsStatic = false, real32 Angle = 0.0f)
{   
	Assert(World->BodyCount < PhysicsConfig::MaxBodies);
	
	physics_body2D Body = {};
    real32 Area = PI * Radius * Radius;
    real32 Mass = Density * Area;
    
    Body.Mass = Mass;
    Body.Density = Density;
    Body.Restitution = Clamp(Restitution, 0.0f, 1.0f);
    Body.Area = Area;
    Body.IsStatic = IsStatic;
    Body.Shape = CIRCLE;
    Body.Radius = Radius;
	Body.StaticFriction = PhysicsConfig::DefaultStaticFriction;
	Body.DynamicFriction = PhysicsConfig::DefaultDynamicFriction;
	Body.Inertia = (1.0f / 2.0f) * Body.Mass * Body.Radius * Body.Radius;
    
    real32 InvMass = 0.0f;
    if(!Body.IsStatic)
    {
        InvMass = 1.0f / Body.Mass;
		Body.InvIntertia = 1.0f / Body.Inertia;
    }
    else
    {
		Body.InvIntertia = 0.0f;
    }
    
    Assert(IsPhysicsBodyValid(World, &Body));
    
	Body.IsCollided = false;
	Body.IsSleeping = false;
	Body.SleepTimer = 0.0f;
	Body.AabbUpdateRequired = true;
	
	uint32 Index = World->BodyCount++;
	World->Bodies[Index] = Body;
	World->PosX[Index] = Position.x;
	World->PosY[Index] = Position.y;
	World->VelX[Index] = 0.0f;
	World->VelY[Index] = 0.0f;
	World->ForceX[Index] = 0.0f;
	World->ForceY[Index] = 0.0f;
	World->InvMass[Index] = InvMass;
	World->Angle[Index] = Angle;
	World->AngularVelocity[Index] = 0.0f;
	World->Awake[Index] = Body.IsStatic ? 0.0f : 1.0f;
	
    return Index;
}

uint32
CreateBoxPhysicsBody2D(physics_world2D* World, vec2 Position, real32 Width, real32 Height, real32 Density, real32 Restitution = 0.0f, bool32 IsStatic = false, real32 Angle = 0.0f)
{   
	Assert(World->BodyCount < PhysicsConfig::MaxBodies);
	
	physics_body2D Body = {};
    real32 Area = Width * Height;
    real32 Mass = Density * Area;
    
    Body.Mass = Mass;
    Body.Density = Density;
    Body.Restitution = Clamp(Restitution, 0.0f, 1.0f);
    Body.Area = Area;
    Body.IsStatic = IsStatic;
    Body.Shape = BOX;
    Body.Width = Width;
    Body.Height = Height;
    Body.StaticFriction = PhysicsConfig::DefaultStaticFriction;
	Body.DynamicFriction = PhysicsConfig::DefaultDynamicFriction;
	
    Body.IsCollided = false;
    
    real32 HalfWidth = Width / 2.0f;
    real32 HalfHeight = Height / 2.0f;
    
    // NOTE: Relative to (0,0)
    Body.Vx[0] = -HalfWidth;  Body.Vy[0] = -HalfHeight; // Top-Left
    Body.Vx[1] = -HalfWidth;  Body.Vy[1] =  HalfHeight; // Bottom-Left
    Body.Vx[2] =  HalfWidth;  Body.Vy[2] =  HalfHeight; // Bottom-Right
    Body.Vx[3] =  HalfWidth;  Body.Vy[3] = -HalfHeight; // Top-Right
    
    ZeroSize(sizeof(Body.TransformedX), Body.TransformedX);
    ZeroSize(sizeof(Body.TransformedY), Body.TransformedY);
	Body.TransformUpdateRequired = true;
    
    Body.Triangles[0] = 0;
    Body.Triangles[1] = 1;
    Body.Triangles[2] = 2;
    Body.Triangles[3] = 2;
    Body.Triangles[4] = 3;
    Body.Triangles[5] = 0;
    
	Body.Inertia = (1.0f / 12.0f) * Body.Mass 
		* (Body.Width * Body.Width + Body.Height * Body.Height);
	
    real32 InvMass = 0.0f;
    if(!Body.IsStatic)
    {
        InvMass = 1.0f / Body.Mass;
		Body.InvIntertia = 1.0f / Body.Inertia;
    }
    else
    {
		Body.InvIntertia = 0;
    }
    
	Assert(IsPhysicsBodyValid(World, &Body));
	
	Body.IsCollided = false;
	Body.IsSleeping = false;
	Body.SleepTimer = 0.0f;
	Body.AabbUpdateRequired = true;
	
	uint32 Index = World->BodyCount++;
	World->Bodies[Index] = Body;
	World->PosX[Index] = Position.x;
	World->PosY[Index] = Position.y;
	World->VelX[Index] = 0.0f;
	World->VelY[Index] = 0.0f;
	World->ForceX[Index] = 0.0f;
	World->ForceY[Index] = 0.0f;
	World->InvMass[Index] = InvMass;
	World->Angle[Index] = Angle;
	World->AngularVelocity[Index] = 0.0f;
	World->Awake[Index] = Body.IsStatic ? 0.0f : 1.0f;
	
    return Index;
}

vec2 FindPolygonCenter(vec2* Vertices, int VerticesCount)
{
	real32 SumX = 0.0f;
    real32 SumY = 0.0f;
    
    for(int i = 0; 
		i < VerticesCount; 
		i++)
    {
        vec2 V = Vertices[i];
        SumX += V.x;
        SumY += V.y;
    }
    
    return vec(SumX / (real32)VerticesCount, SumY / (real32)VerticesCount);
}

inline void
UpdateTransformedVerticesSIMD(physics_world2D* World, uint32 BodyIndex)
{
	physics_body2D* Body = &World->Bodies[BodyIndex];
    if(Body->TransformUpdateRequired)
    {
        f32x4 CosV = F32x4Set1(Cos(World->Angle[BodyIndex]));
        f32x4 SinV = F32x4Set1(Sin(World->Angle[BodyIndex]));
        f32x4 PosX = F32x4Set1(World->PosX[BodyIndex]);
        f32x4 PosY = F32x4Set1(World->PosY[BodyIndex]);
		
        f32x4 Vx = F32x4Load(Body->Vx);
        f32x4 Vy = F32x4Load(Body->Vy);
		
        // Tx = Cos * Vx - Sin * Vy + PosX
        // Ty = Sin * Vx + Cos * Vy + PosY
        f32x4 Tx = F32x4Add(F32x4Sub(F32x4Mul(CosV, Vx), F32x4Mul(SinV, Vy)), PosX);
        f32x4 Ty = F32x4Add(F32x4Add(F32x4Mul(SinV, Vx), F32x4Mul(CosV, Vy)), PosY);
		
        F32x4Store(Body->TransformedX, Tx);
        F32x4Store(Body->TransformedY, Ty);
		
        Body->TransformUpdateRequired = false;
    }
}

inline AABB
GetAABBFromPhysicsBodySIMD(physics_world2D* World, uint32 BodyIndex)
{
	physics_body2D* Body = &World->Bodies[BodyIndex];
	if(Body->AabbUpdateRequired)
	{
		real32 MinX = FLT_MAX;
		real32 MaxX = -FLT_MAX;
		real32 MinY = FLT_MAX;
		real32 MaxY = -FLT_MAX;
		
		if(Body->Shape == CIRCLE)
		{
			MinX = World->PosX[BodyIndex] - Body->Radius;
			MinY = World->PosY[BodyIndex] - Body->Radius;
			
			MaxX = World->PosX[BodyIndex] + Body->Radius;
			MaxY = World->PosY[BodyIndex] + Body->Radius;
		}
		else if(Body->Shape == BOX)
		{
			UpdateTransformedVerticesSIMD(World, BodyIndex);
			
			f32x4 Tx = F32x4Load(Body->TransformedX);
			f32x4 Ty = F32x4Load(Body->TransformedY);
			
			MinX = F32x4MinHorizontal(Tx);
			MaxX = F32x4MaxHorizontal(Tx);
			MinY = F32x4MinHorizontal(Ty);
			MaxY = F32x4MaxHorizontal(Ty);
		}
		else
		{
			LOG_ERROR("unknown shaped physics body!");
		}
		
		World->AabbMinX[BodyIndex] = MinX;
		World->AabbMinY[BodyIndex] = MinY;
		World->AabbMaxX[BodyIndex] = MaxX;
		World->AabbMaxY[BodyIndex] = MaxY;
		Body->AabbUpdateRequired = false;
	}
	
	AABB Result = {};
	Result.Min = vec(World->AabbMinX[BodyIndex], World->AabbMinY[BodyIndex]);
	Result.Max = vec(World->AabbMaxX[BodyIndex], World->AabbMaxY[BodyIndex]);
	return Result;
}

inline void
ProjectBoxVerticesSIMD(const physics_body2D* Body, vec2 Axis, real32* Min, real32* Max)
{
    f32x4 Tx = F32x4Load(Body->TransformedX);
    f32x4 Ty = F32x4Load(Body->TransformedY);
    f32x4 Ax = F32x4Set1(Axis.x);
    f32x4 Ay = F32x4Set1(Axis.y);
	
    // NOTE: 4 dot products in parallel: Dots[i] = Tx[i] * Axis.x + Ty[i] * Axis.y
    f32x4 Dots = F32x4Add(F32x4Mul(Tx, Ax), F32x4Mul(Ty, Ay));
	
    *Min = F32x4MinHorizontal(Dots);
    *Max = F32x4MaxHorizontal(Dots);
}

void
ProjectCircle(vec2 Center, real32 Radius, vec2 Axis, real32* Min, real32* Max)
{
	vec2 Direction = Axis;
    vec2 DirectionAndRadius = Direction * Radius;
    
    vec2 P1 = Center + DirectionAndRadius;
    vec2 P2 = Center - DirectionAndRadius;
    
    *Min = Dot(P1, Axis);
    *Max = Dot(P2, Axis);
    
    if(*Min > *Max)
    {
        SWAP(real32, *Min, *Max);
    }
}

int
FindClosestVertexOnPolygonSIMD(vec2 CircleCenter, const real32* PolygonVertsX, const real32* PolygonVertsY, int PolygonVerticesCount)
{
	if(PolygonVerticesCount == 4)
	{
		f32x4 Vx = F32x4Load(PolygonVertsX);
		f32x4 Vy = F32x4Load(PolygonVertsY);
		f32x4 Dx = F32x4Sub(Vx, F32x4Set1(CircleCenter.x));
		f32x4 Dy = F32x4Sub(Vy, F32x4Set1(CircleCenter.y));
		f32x4 DistSq = F32x4Add(F32x4Mul(Dx, Dx), F32x4Mul(Dy, Dy));
		
		real32 MinDistSq = F32x4MinHorizontal(DistSq);
		uint32 Mask = F32x4MoveMask(F32x4CmpEq(DistSq, F32x4Set1(MinDistSq)));
		if(Mask)
		{
			return (int)FirstSetBitIndex(Mask);
		}
		return 0;
	}
	
	int Result = -1;
    real32 MinDistSq = FLT_MAX;
    
    for(int i = 0; 
		i < PolygonVerticesCount; 
		i++)
    {
        vec2 V = vec(PolygonVertsX[i], PolygonVertsY[i]);
        real32 D = DistanceSquared(V, CircleCenter);
        
        if(D < MinDistSq)
        {
            MinDistSq = D;
            Result = i;
        }
    }
    
    return Result;
}

inline void
WakeBody(physics_world2D* World, uint32 BodyIndex)
{
	physics_body2D* Body = &World->Bodies[BodyIndex];
	if(!Body->IsStatic && Body->IsSleeping)
	{
		Body->IsSleeping = false;
		Body->SleepTimer = 0.0f;
		World->Awake[BodyIndex] = 1.0f;
		Body->TransformUpdateRequired = true;
		Body->AabbUpdateRequired = true;
	}
}

internal void
WakeConnectedSleepingBodies(physics_world2D* World, uint32 SeedIndex)
{
	uint32 Queue[256];
	uint32 Head = 0;
	uint32 Tail = 0;
	
	Queue[Tail++] = SeedIndex;
	
	while(Head < Tail)
	{
		uint32 Curr = Queue[Head++];
		AABB CurrBox = GetAABBFromPhysicsBodySIMD(World, Curr);
		real32 Pad = PhysicsConfig::WakeAabbPadding;
		real32 MinX = CurrBox.Min.x - Pad;
		real32 MinY = CurrBox.Min.y - Pad;
		real32 MaxX = CurrBox.Max.x + Pad;
		real32 MaxY = CurrBox.Max.y + Pad;
		
		for(uint32 i = 0; i < World->BodyCount; i++)
		{
			physics_body2D* Other = &World->Bodies[i];
			if(Other->IsStatic || !Other->IsSleeping)
			{
				continue;
			}
			
			AABB OtherBox = GetAABBFromPhysicsBodySIMD(World, i);
			if(OtherBox.Max.x >= MinX && MaxX >= OtherBox.Min.x &&
			   OtherBox.Max.y >= MinY && MaxY >= OtherBox.Min.y)
			{
				WakeBody(World, i);
				if(Tail < ARRAY_COUNT(Queue))
				{
					Queue[Tail++] = i;
				}
			}
		}
	}
}

inline void
IntegratePhysicsWorld2dSIMD(physics_world2D* World, real32 ElapsedTime)
{
	uint32 BodyCount = World->BodyCount;
	
	real32 GravStepX = World->Gravity.x * World->ForceMultiplier * ElapsedTime;
	real32 GravStepY = World->Gravity.y * World->ForceMultiplier * ElapsedTime;
	real32 LinearDampFactor = MAX(1.0f - PhysicsConfig::LinearDamping * ElapsedTime, 0.0f);
	real32 AngularDampFactor = MAX(1.0f - PhysicsConfig::AngularDamping * ElapsedTime, 0.0f);
	
	f32x4 GravX = F32x4Set1(GravStepX);
	f32x4 GravY = F32x4Set1(GravStepY);
	f32x4 Dt = F32x4Set1(ElapsedTime);
	f32x4 LinearDamp = F32x4Set1(LinearDampFactor);
	f32x4 AngularDamp = F32x4Set1(AngularDampFactor);
	f32x4 One = F32x4Set1(1.0f);
	f32x4 Zero = F32x4Set1(0.0f);
	
	uint32 i = 0;
	for(; i + 3 < BodyCount; i += 4)
	{
		f32x4 Awake = F32x4Load(&World->Awake[i]);
		f32x4 InvM  = F32x4Mul(F32x4Load(&World->InvMass[i]), Awake);
		f32x4 Fx    = F32x4Load(&World->ForceX[i]);
		f32x4 Fy    = F32x4Load(&World->ForceY[i]);
		f32x4 Vx    = F32x4Load(&World->VelX[i]);
		f32x4 Vy    = F32x4Load(&World->VelY[i]);
		f32x4 Px    = F32x4Load(&World->PosX[i]);
		f32x4 Py    = F32x4Load(&World->PosY[i]);
		f32x4 Ang   = F32x4Load(&World->Angle[i]);
		f32x4 AngV  = F32x4Load(&World->AngularVelocity[i]);
		
		// NOTE: Vel = (Vel * LinearDamp + ActiveInvMass * (Gravity * ForceMultiplier * dt + Force * dt)) * Awake
		// NOTE: Preserve AngularVelocity for static kinematic bodies (Awake == 0) while damping awake dynamic bodies
		f32x4 EffectiveAngDamp = F32x4Add(F32x4Sub(One, Awake), F32x4Mul(AngularDamp, Awake));
		
		Vx = F32x4Mul(F32x4Add(F32x4Mul(Vx, LinearDamp), 
							   F32x4Mul(InvM, 
										F32x4Add(GravX, 
												 F32x4Mul(Fx, Dt)
												 )
										)
							   ),
					  Awake
					  );
		
		Vy = F32x4Mul(F32x4Add(
							   F32x4Mul(Vy, LinearDamp),
							   F32x4Mul(InvM, 
										F32x4Add(GravY, 
												 F32x4Mul(Fy, Dt)
												 )
										)
							   ), 
					  Awake
					  );
		
		AngV = F32x4Mul(AngV, EffectiveAngDamp);
		
		// NOTE: Pos += Vel * dt
		Px  = F32x4Add(Px, F32x4Mul(Vx, Dt));
		Py  = F32x4Add(Py, F32x4Mul(Vy, Dt));
		
		// NOTE: Angle += AngVel * dt
		Ang = F32x4Add(Ang, F32x4Mul(AngV, Dt));
		
		F32x4Store(&World->VelX[i], Vx);
		F32x4Store(&World->VelY[i], Vy);
		F32x4Store(&World->AngularVelocity[i], AngV);
		F32x4Store(&World->PosX[i], Px);
		F32x4Store(&World->PosY[i], Py);
		F32x4Store(&World->Angle[i], Ang);
		F32x4Store(&World->ForceX[i], Zero);
		F32x4Store(&World->ForceY[i], Zero);
	}
	
	for(; i < BodyCount; i++)
	{
		if(World->Awake[i] > 0.0f && World->InvMass[i] > 0.0f)
		{
			real32 InvM = World->InvMass[i];
			World->VelX[i] = World->VelX[i] * LinearDampFactor + InvM * (GravStepX + World->ForceX[i] * ElapsedTime);
			World->VelY[i] = World->VelY[i] * LinearDampFactor + InvM * (GravStepY + World->ForceY[i] * ElapsedTime);
			World->AngularVelocity[i] *= AngularDampFactor;
			World->PosX[i] += World->VelX[i] * ElapsedTime;
			World->PosY[i] += World->VelY[i] * ElapsedTime;
			World->Angle[i] += World->AngularVelocity[i] * ElapsedTime;
		}
		else
		{
			World->VelX[i] = 0.0f;
			World->VelY[i] = 0.0f;
			if(World->Bodies[i].IsStatic)
			{
				World->Angle[i] += World->AngularVelocity[i] * ElapsedTime;
			}
			else
			{
				World->AngularVelocity[i] = 0.0f;
			}
		}
		World->ForceX[i] = 0.0f;
		World->ForceY[i] = 0.0f;
	}
}

internal void
UpdatePhysicsWorldSleepState(physics_world2D* World, real32 Dt)
{
	real32 SleepLinearThreshSq = PhysicsConfig::SleepLinearThreshold * PhysicsConfig::SleepLinearThreshold;
	
	for(uint32 i = 0; i < World->BodyCount; i++)
	{
		physics_body2D* Body = &World->Bodies[i];
		if(Body->IsStatic || Body->IsSleeping)
		{
			continue;
		}
		
		real32 Vx = World->VelX[i];
		real32 Vy = World->VelY[i];
		real32 SpeedSq = Vx * Vx + Vy * Vy;
		real32 AbsAngVel = Abs(World->AngularVelocity[i]);
		
		if(Body->IsCollided &&
		   SpeedSq <= SleepLinearThreshSq &&
		   AbsAngVel <= PhysicsConfig::SleepAngularThreshold)
		{
			Body->SleepTimer += Dt;
			if(Body->SleepTimer >= PhysicsConfig::TimeToSleep)
			{
				Body->IsSleeping = true;
				World->Awake[i] = 0.0f;
				World->VelX[i] = 0.0f;
				World->VelY[i] = 0.0f;
				World->AngularVelocity[i] = 0.0f;
				World->ForceX[i] = 0.0f;
				World->ForceY[i] = 0.0f;
			}
		}
		else
		{
			Body->SleepTimer = 0.0f;
		}
	}
}
