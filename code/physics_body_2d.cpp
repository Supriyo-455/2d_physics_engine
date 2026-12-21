bool32
IsPhysicsBodyValid(physics_world2D* World, physics_body2D* Body)
{   
	// TODO: Create a function to compare real values
    if(Body->Area < World->MinBodySize)
    {
        LOG_ERROR("Unable to initialize physics body with area, %0.2f; Where min-area allowed is %0.2f\n", Body->Area, World->MinBodySize);
        
        // NOTE: Empty body 
        return false;
    }
    
	// TODO: Create a function to compare real values
    if(Body->Area > World->MaxBodySize)
    {
        LOG_ERROR("Unable to initialize physics body with area, %0.2f; Where max-area allowed is %0.2f\n", Body->Area, World->MaxBodySize);
        
        // NOTE: Empty body 
        return false;
    }
	
    // TODO: Create a function to compare real values
    if(Body->Density < World->MinDensity)
    {
        LOG_ERROR("Unable to initialize physics body with density, %0.2f; Where min-density allowed is %0.2f\n", Body->Density, World->MinDensity);
        
        // NOTE: Empty body 
        return false;
    }
    
	// TODO: Create a function to compare real values
    if(Body->Density > World->MaxDensity)
    {
        LOG_ERROR("Unable to initialize physics body with density, %0.2f; Where max-density allowed is %0.2f\n", Body->Density, World->MaxDensity);
        
        // NOTE: Empty body 
        return false;
    }
    
    return true;
}

physics_body2D 
CreateCirclePhysicsBody2D(physics_world2D* World, vec2 Position, real32 Radius, real32 Density, real32 Restitution = 0.0f, bool32 IsStatic = false)
{   
    TIMED_FUNCTION;
	
	physics_body2D Body = {};
    real32 Area = PI * Radius * Radius;
    real32 Mass = Density * Area;
    
    Body.AngularVelocity = 0.0f;
    Body.LinearVelocity = vec(0.0f, 0.0f);
    Body.Position = Position;
    Body.Angle = 0.0f;
    Body.Mass = Mass;
    Body.Density = Density;
    Body.Restitution = Clamp(Restitution, 0.0f, 1.0f);
    Body.Area = Area;
    Body.IsStatic = IsStatic;
    Body.Shape = CIRCLE;
    Body.Radius = Radius;
    Body.Force = vec(0.0f, 0.0f);
	Body.StaticFriction = 0.6f;
	Body.DynamicFriction = 0.4f;
	Body.Inertia = (1.0f / 2.0f) * Body.Mass * Body.Radius * Body.Radius;
    
    if(!Body.IsStatic)
    {
        Body.InvMass = 1.0f / Body.Mass;
		Body.InvIntertia = 1.0f / Body.Inertia;
    }
    else
    {
        Body.InvMass = 0.0f;
		Body.InvIntertia = 0.0f;
    }
    
    Assert(IsPhysicsBodyValid(World, &Body));
    
	Body.AabbUpdateRequired = true;
	
    return Body;
}

physics_body2D 
CreateBoxPhysicsBody2D(physics_world2D* World, vec2 Position, real32 Width, real32 Height, real32 Density, real32 Restitution = 0.0f, bool32 IsStatic = false)
{   
    TIMED_FUNCTION;
	
	physics_body2D Body = {};
    real32 Area = Width * Height;
    real32 Mass = Density * Area;
    
    Body.AngularVelocity = 0.0f;
    Body.LinearVelocity = vec(0.0f, 0.0f);
    Body.Position = Position;
    Body.Angle = 0.0f;
    Body.Mass = Mass;
    Body.Density = Density;
    Body.Restitution = Clamp(Restitution, 0.0f, 1.0f);
    Body.Area = Area;
    Body.IsStatic = IsStatic;
    Body.Shape = BOX;
    Body.Width = Width;
    Body.Height = Height;
    Body.Force = vec(0.0f, 0.0f);
    Body.StaticFriction = 0.6f;
	Body.DynamicFriction = 0.4f;
	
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
	
    if(!Body.IsStatic)
    {
        Body.InvMass = 1.0f / Body.Mass;
		Body.InvIntertia = 1.0f / Body.Inertia;
    }
    else
    {
        Body.InvMass = 0.0f;
		Body.InvIntertia = 0;
    }
    
	Assert(IsPhysicsBodyValid(World, &Body));
	
	Body.AabbUpdateRequired = true;
	
    return Body;
}

vec2 FindPolygonCenter(vec2* Vertices, int VerticesCount)
{
    TIMED_FUNCTION;
	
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
UpdateTransformedVerticesSCALAR(physics_body2D* Body)
{
    TIMED_FUNCTION;
	
    if(Body->TransformUpdateRequired)
    {
        real32 CosV = Cos(Body->Angle);
        real32 SinV = Sin(Body->Angle);
        real32 PosX = Body->Position.x;
        real32 PosY = Body->Position.y;
		
        for(int i = 0; i < 4; i++)
        {
            real32 Vx = Body->Vx[i];
            real32 Vy = Body->Vy[i];
			
            Body->TransformedX[i] = (CosV * Vx - SinV * Vy) + PosX;
            Body->TransformedY[i] = (SinV * Vx + CosV * Vy) + PosY;
        }
		
        Body->TransformUpdateRequired = false;
    }
}

inline void
UpdateTransformedVerticesSIMD(physics_body2D* Body)
{
    TIMED_FUNCTION;
	
    if(Body->TransformUpdateRequired)
    {
        f32x4 CosV = F32x4Set1(Cos(Body->Angle));
        f32x4 SinV = F32x4Set1(Sin(Body->Angle));
        f32x4 PosX = F32x4Set1(Body->Position.x);
        f32x4 PosY = F32x4Set1(Body->Position.y);
		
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
GetAABBFromPhysicsBodySCALAR(physics_body2D* Body)
{
    TIMED_FUNCTION;
	
    if(Body->AabbUpdateRequired)
    {
        real32 MinX = FLT_MAX;
        real32 MaxX = -FLT_MAX;
        real32 MinY = FLT_MAX;
        real32 MaxY = -FLT_MAX;
		
        if(Body->Shape == CIRCLE)
        {
            MinX = Body->Position.x - Body->Radius;
            MinY = Body->Position.y - Body->Radius;
            MaxX = Body->Position.x + Body->Radius;
            MaxY = Body->Position.y + Body->Radius;
        }
        else if(Body->Shape == BOX)
        {
            UpdateTransformedVerticesSCALAR(Body);
			
            for(int i = 0; i < 4; i++)
            {
                real32 X = Body->TransformedX[i];
                real32 Y = Body->TransformedY[i];
				
                if(X < MinX) MinX = X;
                if(X > MaxX) MaxX = X;
                if(Y < MinY) MinY = Y;
                if(Y > MaxY) MaxY = Y;
            }
        }
        else
        {
            LOG_ERROR("unknown shaped physics body!");
        }
		
        Body->Aabb.Min = vec(MinX, MinY);
        Body->Aabb.Max = vec(MaxX, MaxY);
        Body->AabbUpdateRequired = false;
    }
	
    return Body->Aabb;
}

inline AABB
GetAABBFromPhysicsBodySIMD(physics_body2D* Body)
{
	TIMED_FUNCTION;
	
	if(Body->AabbUpdateRequired)
	{
		real32 MinX = FLT_MAX;
		real32 MaxX = -FLT_MAX;
		real32 MinY = FLT_MAX;
		real32 MaxY = -FLT_MAX;
		
		if(Body->Shape == CIRCLE)
		{
			MinX = Body->Position.x - Body->Radius;
			MinY = Body->Position.y - Body->Radius;
			
			MaxX = Body->Position.x + Body->Radius;
			MaxY = Body->Position.y + Body->Radius;
		}
		else if(Body->Shape == BOX)
		{
			UpdateTransformedVerticesSIMD(Body);
			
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
		
		Body->Aabb.Min = vec(MinX, MinY);
		Body->Aabb.Max = vec(MaxX, MaxY);
		Body->AabbUpdateRequired = false;
	}
	
	return Body->Aabb;
}

void
ProjectVerticesSCALAR(vec2* Vertices, int VerticesCount, vec2 Axis, real32* Min, real32* Max)
{
    TIMED_FUNCTION;
	
	*Min = FLT_MAX;
    *Max = -FLT_MAX;
    
    for(int i = 0; 
		i < VerticesCount; 
		i++)
    {
        vec2 V = Vertices[i];
        real32 Proj = Dot(V, Axis);
        
        if(Proj < *Min)
            *Min = Proj;
        if(Proj > *Max)
            *Max = Proj;
    }
}

inline void
ProjectBoxVerticesSIMD(const physics_body2D* Body, vec2 Axis, real32* Min, real32* Max)
{
    TIMED_FUNCTION;
	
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
    TIMED_FUNCTION;
	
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
FindClosestVertexOnPolygon(vec2 CircleCenter, const real32* PolygonVertsX, const real32* PolygonVertsY, int PolygonVerticesCount)
{
    TIMED_FUNCTION;
	
	int Result = -1;
    real32 MinDistance = FLT_MAX;
    
    for(int i = 0; 
		i < PolygonVerticesCount; 
		i++)
    {
        vec2 V = vec(PolygonVertsX[i], PolygonVertsY[i]);
		// TODO: Convert this distance calculation math to simd
        real32 D = Distance(V, CircleCenter);
        
        if(D < MinDistance)
        {
            MinDistance = D;
            Result = i;
        }
    }
    
    return Result;
}

// TODO: Physics Integration Substep Loop
inline void
MovePhysicsBody(physics_body2D* Body, real32 ElapsedTime)
{
    TIMED_FUNCTION;
	
	Body->Position = Body->Position + Body->LinearVelocity * ElapsedTime;
    Body->TransformUpdateRequired = true;
	Body->AabbUpdateRequired = true;
}

// TODO: Physics Integration Substep Loop
inline void
RotatePhysicsBody(physics_body2D* Body, real32 ElapsedTime)
{
    TIMED_FUNCTION;
	
	Body->Angle = Body->Angle + Body->AngularVelocity * ElapsedTime;
    Body->TransformUpdateRequired = true;
	Body->AabbUpdateRequired = true;
}

// TODO: Physics Integration Substep Loop
inline void
ApplyForce(physics_body2D* Body, real32 ElapsedTime)
{
    TIMED_FUNCTION;
	
	if (Body->Mass > 0.0f)
    {
        vec2 Acceleration = Body->Force * Body->InvMass;
        Body->LinearVelocity = Body->LinearVelocity + Acceleration * ElapsedTime;
        Body->TransformUpdateRequired = true;
		Body->AabbUpdateRequired = true;
    }
}

// TODO: Physics Integration Substep Loop
inline void
ApplyGravity(physics_body2D* Body, vec2 Gravity, real32 ForceMultiplier, real32 ElapsedTime)
{
    TIMED_FUNCTION;
	
	if (Body->Mass > 0.0f)
    {
        vec2 Acceleration = Gravity * Body->InvMass * ForceMultiplier;
        Body->LinearVelocity = Body->LinearVelocity + Acceleration * ElapsedTime;
        Body->TransformUpdateRequired = true;
		Body->AabbUpdateRequired = true;
    }
}
