collision_manifold
CreateCollisionManifold(uint32 BodyAIndex, 
						uint32 BodyBIndex, 
						vec2 OutNormal, 
						real32 OutDepth, 
						vec2 Contact1, 
						vec2 Contact2, 
						uint32 ContactCount)
{
	collision_manifold CollisionManifold = {};
	
	CollisionManifold.BodyAIndex = BodyAIndex;
	CollisionManifold.BodyBIndex = BodyBIndex;
	CollisionManifold.OutNormal = OutNormal;
	CollisionManifold.OutDepth = OutDepth;
	CollisionManifold.Contact1 = Contact1;
	CollisionManifold.Contact2 = Contact2;
	CollisionManifold.ContactCount = ContactCount;
	
	return CollisionManifold;
}

contact_pair
CreateContactPair(uint32 BodyAIndex, uint32 BodyBIndex)
{
	contact_pair Pair = {};
	
	Pair.BodyAIndex = BodyAIndex;
	Pair.BodyBIndex = BodyBIndex;
	
	return Pair;
}

bool32
IntersectAABBs(AABB BodyA_AABB, AABB BodyB_AABB)
{
	bool32 Collided = true;
	
	if(BodyB_AABB.Max.x <= BodyA_AABB.Min.x || 
	   BodyA_AABB.Max.x <= BodyB_AABB.Min.x ||
	   BodyB_AABB.Max.y <= BodyA_AABB.Min.y ||
	   BodyA_AABB.Max.y <= BodyB_AABB.Min.y)
	{
		Collided = false;
	}
	
	return Collided;
}

// TODO: Contact Point Search for Boxes (4 Edges Simultaneously)
void
FindClosestPointAndMinDistanceFromALineSegment(vec2 LineSegA, 
											   vec2 LineSegB, 
											   vec2 P,
											   real32* MinDistance,
											   vec2* ClosestPoint)
{
	vec2 AB = LineSegB - LineSegA;
	vec2 AP = P - LineSegA;
	
	real32 DistSq = Dot(AB, AB);
	real32 Proj = Dot(AB, AP);
	
	real32 D = Proj / DistSq;
	
	if(RealLessThanOrEqual(D, 0.0f))
	{
		*ClosestPoint = LineSegA;
	}
	else if(RealGreaterThanOrEqual(D, 1.0f))
	{
		*ClosestPoint = LineSegB;
	}
	else
	{
		*ClosestPoint = LineSegA + AB * D;
	}
	
	*MinDistance = DistanceSquared(P, *ClosestPoint);
}

// TODO: Contact Point Search for Boxes (4 Edges Simultaneously)
internal void FindClosestPointAgainstBoxEdgesSIMD(f32x4 Ax, f32x4 Ay, f32x4 ABx, f32x4 ABy, f32x4 ABDotAB,
                                                  real32 PointX, real32 PointY,
                                                  real32* MinDistance, vec2* Contact1, vec2* Contact2, uint32* ContactCount);

void
FindContactPointsCircleAndPolygonSIMD(vec2 CircleCenter, 
									  real32 CircleRadius, 
									  vec2 PolygonCenter, 
									  const real32* PolygonVertsX, 
									  const real32* PolygonVertsY, 
									  int PolygonVerticesCount,
									  vec2* ContactPoint)
{
	if(PolygonVerticesCount == 4)
	{
		f32x4 Ax = F32x4Load(PolygonVertsX);
		f32x4 Ay = F32x4Load(PolygonVertsY);
		f32x4 ABx = F32x4Sub(F32x4RotateLeft1(Ax), Ax);
		f32x4 ABy = F32x4Sub(F32x4RotateLeft1(Ay), Ay);
		f32x4 ABDotAB = F32x4Add(F32x4Mul(ABx, ABx), F32x4Mul(ABy, ABy));
		
		real32 MinDistance = FLT_MAX;
		vec2 UnusedContact2 = {};
		uint32 UnusedCount = 0;
		FindClosestPointAgainstBoxEdgesSIMD(Ax, Ay, ABx, ABy, ABDotAB,
											CircleCenter.x, CircleCenter.y,
											&MinDistance, ContactPoint, &UnusedContact2, &UnusedCount);
		return;
	}
	
	real32 MinDistance = FLT_MAX;
    real32 Distance;
	vec2 Point = vec(0.0f, 0.0f);
	
	for(int i = 0; 
		i < PolygonVerticesCount; 
		i++)
    {
        int Next = (i + 1) % PolygonVerticesCount;
        vec2 A = vec(PolygonVertsX[i], PolygonVertsY[i]);
		vec2 B = vec(PolygonVertsX[Next], PolygonVertsY[Next]);
		
		FindClosestPointAndMinDistanceFromALineSegment(A, B, CircleCenter, 
													   &Distance, 
													   &Point);
		
		if(RealLessThan(Distance, MinDistance))
		{
			MinDistance = Distance;
			ContactPoint->x = Point.x;
			ContactPoint->y = Point.y;
		}
	}
}

void
FindContactPointsCircles(vec2 CenterA, 
						 real32 RadiusA, 
						 vec2 CenterB, 
						 real32 RadiusB, 
						 vec2* ContactPoint)
{
    vec2 A2B = CenterB - CenterA;
	vec2 Direction = Normalize(A2B);
	*ContactPoint = CenterA + Direction * RadiusA;
}

internal void
FindClosestPointAgainstBoxEdgesSIMD(f32x4 Ax, f32x4 Ay, f32x4 ABx, f32x4 ABy, f32x4 ABDotAB,
                                    real32 PointX, real32 PointY,
                                    real32* MinDistance, vec2* Contact1, vec2* Contact2, uint32* ContactCount)
{
    f32x4 Px = F32x4Set1(PointX);
    f32x4 Py = F32x4Set1(PointY);
	
    f32x4 APx = F32x4Sub(Px, Ax);
    f32x4 APy = F32x4Sub(Py, Ay);
    f32x4 Proj = F32x4Add(F32x4Mul(ABx, APx), F32x4Mul(ABy, APy));
	
    // NOTE: Branchless clamp(Proj / ABDotAB, 0.0f, 1.0f) across all 4 edges
    f32x4 D = F32x4Div(Proj, ABDotAB);
    D = F32x4Max(F32x4Set1(0.0f), F32x4Min(F32x4Set1(1.0f), D));
	
    f32x4 Cx = F32x4Add(Ax, F32x4Mul(ABx, D));
    f32x4 Cy = F32x4Add(Ay, F32x4Mul(ABy, D));
	
    f32x4 Dx = F32x4Sub(Px, Cx);
    f32x4 Dy = F32x4Sub(Py, Cy);
    f32x4 DistSq = F32x4Add(F32x4Mul(Dx, Dx), F32x4Mul(Dy, Dy));
	
    real32 BestForPoint = F32x4MinHorizontal(DistSq);
    real32 ContactDistEpsilon = 0.001f;
    if(RealLessThanOrEqual(BestForPoint, *MinDistance, ContactDistEpsilon))
    {
        real32 DistArr[4], CxArr[4], CyArr[4];
        F32x4StoreUnaligned(DistArr, DistSq);
        F32x4StoreUnaligned(CxArr, Cx);
        F32x4StoreUnaligned(CyArr, Cy);
		
        for(int e = 0; e < 4; e++)
        {
            vec2 Closest = { CxArr[e], CyArr[e] };
            if(RealLessThan(DistArr[e], *MinDistance, ContactDistEpsilon))
            {
                *MinDistance = DistArr[e];
                *ContactCount = 1;
                *Contact1 = Closest;
            }
            else if(Equals(*MinDistance, DistArr[e], ContactDistEpsilon))
            {
                if(*ContactCount == 0)
                {
                    *MinDistance = DistArr[e];
                    *ContactCount = 1;
                    *Contact1 = Closest;
                }
                else if(!Equals(*Contact1, Closest))
                {
                    *ContactCount = 2;
                    *Contact2 = Closest;
                    if(DistArr[e] < *MinDistance)
                    {
                        *MinDistance = DistArr[e];
                    }
                }
            }
        }
    }
}

void
FindContactPointsBoxesSIMD(const real32* VerticesAX, const real32* VerticesAY, int VerticesACount,
						   const real32* VerticesBX, const real32* VerticesBY, int VerticesBCount,
						   vec2* Contact1, vec2* Contact2, uint32* ContactCount)
{
    TIMED_FUNCTION;
	
    real32 MinDistance = FLT_MAX;
	
    // NOTE: Precompute Box B's 4 edges once
    f32x4 Bx0 = F32x4Load(VerticesBX);
    f32x4 By0 = F32x4Load(VerticesBY);
    f32x4 ABx_B = F32x4Sub(F32x4RotateLeft1(Bx0), Bx0);
    f32x4 ABy_B = F32x4Sub(F32x4RotateLeft1(By0), By0);
    f32x4 ABDotAB_B = F32x4Add(F32x4Mul(ABx_B, ABx_B), F32x4Mul(ABy_B, ABy_B));
	
    for(int i = 0; i < VerticesACount; i++)
    {
        FindClosestPointAgainstBoxEdgesSIMD(Bx0, By0, ABx_B, ABy_B, ABDotAB_B,
                                            VerticesAX[i], VerticesAY[i],
                                            &MinDistance, Contact1, Contact2, ContactCount);
    }
	
    // NOTE: Precompute Box A's 4 edges once
    f32x4 Ax0 = F32x4Load(VerticesAX);
    f32x4 Ay0 = F32x4Load(VerticesAY);
    f32x4 ABx_A = F32x4Sub(F32x4RotateLeft1(Ax0), Ax0);
    f32x4 ABy_A = F32x4Sub(F32x4RotateLeft1(Ay0), Ay0);
    f32x4 ABDotAB_A = F32x4Add(F32x4Mul(ABx_A, ABx_A), F32x4Mul(ABy_A, ABy_A));
	
    for(int i = 0; i < VerticesBCount; i++)
    {
        FindClosestPointAgainstBoxEdgesSIMD(Ax0, Ay0, ABx_A, ABy_A, ABDotAB_A,
                                            VerticesBX[i], VerticesBY[i],
                                            &MinDistance, Contact1, Contact2, ContactCount);
    }
}

void
FindContactPointsSIMD(physics_world2D* World, uint32 BodyAIndex, uint32 BodyBIndex, 
					  vec2* Contact1, vec2* Contact2, uint32* ContactPoints)
{
	physics_body2D* BodyA = &World->Bodies[BodyAIndex];
	physics_body2D* BodyB = &World->Bodies[BodyBIndex];
	vec2 PosA = vec(World->PosX[BodyAIndex], World->PosY[BodyAIndex]);
	vec2 PosB = vec(World->PosX[BodyBIndex], World->PosY[BodyBIndex]);
	
	*Contact1 = vec(0.0f, 0.0f);
	*Contact2 = vec(0.0f, 0.0f);
	*ContactPoints = 0;
	
	if(BodyA->Shape == CIRCLE && BodyB->Shape == CIRCLE)
    {
		FindContactPointsCircles(PosA, BodyA->Radius, 
								 PosB, BodyB->Radius, 
								 Contact1);
		*ContactPoints = 1;
	}
    else if(BodyA->Shape == BOX && BodyB->Shape == BOX)
    {
		UpdateTransformedVerticesSIMD(World, BodyAIndex);
		int VerticesACount = ARRAY_COUNT(BodyA->Vx);
		
		UpdateTransformedVerticesSIMD(World, BodyBIndex);
		int VerticesBCount = ARRAY_COUNT(BodyB->Vx);
		
		FindContactPointsBoxesSIMD(BodyA->TransformedX,
								   BodyA->TransformedY,
								   VerticesACount,
								   BodyB->TransformedX,
								   BodyB->TransformedY,
								   VerticesBCount,
								   Contact1,
								   Contact2,
								   ContactPoints);
	}
    else
    {
        // NOTE: Either one of them is box and circle
        // NOTE: Always pass the circle body in the first parameter
        
        if(BodyA->Shape == CIRCLE)
        {
			UpdateTransformedVerticesSIMD(World, BodyBIndex);
			int PolygonVertsCount = ARRAY_COUNT(BodyB->Vx);
			
			FindContactPointsCircleAndPolygonSIMD(PosA,
												  BodyA->Radius, 
												  PosB, 
												  BodyB->TransformedX,
												  BodyB->TransformedY,
												  PolygonVertsCount,
												  Contact1);
			*ContactPoints = 1;
		}
        else
        {
			UpdateTransformedVerticesSIMD(World, BodyAIndex);
			int PolygonVertsCount = ARRAY_COUNT(BodyA->Vx);
			
			FindContactPointsCircleAndPolygonSIMD(PosB,
												  BodyB->Radius, 
												  PosA, 
												  BodyA->TransformedX,
												  BodyA->TransformedY,
												  PolygonVertsCount,
												  Contact1);
			*ContactPoints = 1;
		}
    }
}

bool32
IntersectCircles(vec2 CenterA, real32 RadiusA, 
                 vec2 CenterB, real32 RadiusB, 
                 vec2* OutNormal, real32* OutDepth)
{
	*OutNormal = vec(0.0f, 0.0f);
    *OutDepth = 0.0f;
    
    real32 distance = Distance(CenterA, CenterB);
    real32 Radii = RadiusA + RadiusB;
    
    if(RealGreaterThanOrEqual(distance, Radii))
    {
        return false;
    }
    
    *OutNormal = Normalize(CenterB - CenterA);
    *OutDepth = Radii - distance;
    
    return true;
}

bool32
IntersectPolygons(physics_world2D* World, uint32 BodyAIndex, uint32 BodyBIndex,
                  vec2* OutNormal, real32* OutDepth)
{
    TIMED_FUNCTION;
	
	physics_body2D* BodyA = &World->Bodies[BodyAIndex];
	physics_body2D* BodyB = &World->Bodies[BodyBIndex];
	
	*OutNormal = vec(0.0f, 0.0f);
    *OutDepth = FLT_MAX;
    
    UpdateTransformedVerticesSIMD(World, BodyAIndex);
    UpdateTransformedVerticesSIMD(World, BodyBIndex);
    
	int VertsCountA = ARRAY_COUNT(BodyA->Vx);
	int VertsCountB = ARRAY_COUNT(BodyB->Vx);
	
	// NOTE: Opposite edges of a box are parallel, so testing i = 0, 1 covers both perpendicular axes (Cos/Sin and -Sin/Cos)
    int AxisCountA = (BodyA->Shape == BOX) ? 2 : VertsCountA;
	int AxisCountB = (BodyB->Shape == BOX) ? 2 : VertsCountB;
    
	for(int i = 0; 
		i < AxisCountA;
		i++)
    {
        int Next = (i + 1) % VertsCountA;
        vec2 Va = vec(BodyA->TransformedX[i], BodyA->TransformedY[i]);
        vec2 Vb = vec(BodyA->TransformedX[Next], BodyA->TransformedY[Next]);
        
        vec2 Edge = Vb - Va;
        // NOTE: Axis is the normal vector of Edge
        vec2 Axis = vec(0.0f, 0.0f);
        real32 AxisDepth = 0.0f;
        real32 MinA, MaxA, MinB, MaxB;
        
        Axis = vec(-Edge.y, Edge.x);
        Axis = Normalize(Axis);
        
        ProjectBoxVerticesSIMD(BodyA, Axis, &MinA, &MaxA);
        ProjectBoxVerticesSIMD(BodyB, Axis, &MinB, &MaxB);
        
        if(MinA >= MaxB || MinB >= MaxA)
            return false;
        
        AxisDepth = MIN(MaxB - MinA, MaxA - MinB);
		
        if(RealLessThan(AxisDepth, *OutDepth))
        {
            *OutDepth = AxisDepth;
            *OutNormal = Axis;
        }
    }
    
    for(int i = 0; 
		i < AxisCountB; 
		i++)
    {
        int Next = (i + 1) % VertsCountB;
        vec2 Va = vec(BodyB->TransformedX[i], BodyB->TransformedY[i]);
        vec2 Vb = vec(BodyB->TransformedX[Next], BodyB->TransformedY[Next]);
        
        vec2 Edge = Vb - Va;
        
        // NOTE: Axis is the normal vector of Edge
        vec2 Axis = vec(0.0f, 0.0f);
        real32 AxisDepth = 0.0f;
        real32 MinA, MaxA, MinB, MaxB;
        
        Axis = vec(-Edge.y, Edge.x);
        Axis = Normalize(Axis);
        
        ProjectBoxVerticesSIMD(BodyB, Axis, &MinA, &MaxA);
        ProjectBoxVerticesSIMD(BodyA, Axis, &MinB, &MaxB);
        
        
        if(MinA >= MaxB || MinB >= MaxA)
            return false;
        
        AxisDepth = MIN(MaxB - MinA, MaxA - MinB);
		
        if(RealLessThan(AxisDepth, *OutDepth))
        {
            *OutDepth = AxisDepth;
            *OutNormal = Axis;
        }
    }
    
    *OutDepth /= Magnitude(*OutNormal);
    *OutNormal = Normalize(*OutNormal);
    
    vec2 Direction = vec(World->PosX[BodyBIndex] - World->PosX[BodyAIndex],
                         World->PosY[BodyBIndex] - World->PosY[BodyAIndex]);
    if(Dot(Direction, *OutNormal) < 0.0f)
    {
        *OutNormal = -(*OutNormal);
    }
    
    return true;
}

bool32
IntersectCircleAndPolygon(physics_world2D* World, uint32 CircleIndex, uint32 PolygonIndex, 
                          vec2* OutNormal, real32* OutDepth)
{
    TIMED_FUNCTION;
	
	physics_body2D* Circle = &World->Bodies[CircleIndex];
	physics_body2D* Polygon = &World->Bodies[PolygonIndex];
	vec2 CirclePos = vec(World->PosX[CircleIndex], World->PosY[CircleIndex]);
	vec2 PolygonPos = vec(World->PosX[PolygonIndex], World->PosY[PolygonIndex]);
	
	Assert(Circle->Shape == CIRCLE);
    Assert(Polygon->Shape != CIRCLE);
    
    *OutNormal = vec(0.0f, 0.0f);
    *OutDepth = FLT_MAX;
    
    UpdateTransformedVerticesSIMD(World, PolygonIndex);
    int PolygonVertsCount = ARRAY_COUNT(Polygon->Vx);
    int PolygonAxisCount = (Polygon->Shape == BOX) ? 2 : PolygonVertsCount;
	
    for(int i = 0; 
		i < PolygonAxisCount; 
		i++)
    {
        int Next = (i + 1) % PolygonVertsCount;
        vec2 Va = vec(Polygon->TransformedX[i], Polygon->TransformedY[i]);
        vec2 Vb = vec(Polygon->TransformedX[Next], Polygon->TransformedY[Next]);
        
        vec2 Edge = Vb - Va;
        
        // NOTE: Axis is the normal vector of Edge
        vec2 Axis = vec(0.0f, 0.0f);
        real32 AxisDepth = 0.0f;
        real32 MinA, MaxA, MinB, MaxB;
        
        Axis = vec(-Edge.y, Edge.x);
        Axis = Normalize(Axis);
        
        ProjectBoxVerticesSIMD(Polygon, Axis, &MinA, &MaxA);
        ProjectCircle(CirclePos, Circle->Radius, Axis, &MinB, &MaxB);
        
        if(MinA >= MaxB || MinB >= MaxA)
            return false;
        
        AxisDepth = MIN(MaxB - MinA, MaxA - MinB);
		
        if(RealLessThan(AxisDepth, *OutDepth))
        {
            *OutDepth = AxisDepth;
            *OutNormal = Axis;
        }
    }
    
    {
        int ClosestPointIndex = FindClosestVertexOnPolygon(CirclePos, 
														   Polygon->TransformedX,
														   Polygon->TransformedY,
														   PolygonVertsCount);
        vec2 ClosestPoint = vec(Polygon->TransformedX[ClosestPointIndex],
                                Polygon->TransformedY[ClosestPointIndex]);
        
        vec2 Axis = vec(0.0f, 0.0f);
        real32 AxisDepth = 0.0f;
        real32 MinA, MaxA, MinB, MaxB;
        
        Axis = ClosestPoint - CirclePos;
        Axis = Normalize(Axis);
        
        ProjectBoxVerticesSIMD(Polygon, Axis, &MinA, &MaxA);
        ProjectCircle(CirclePos, Circle->Radius, Axis, &MinB, &MaxB);
        
        if(MinA >= MaxB || MinB >= MaxA)
            return false;
        
        AxisDepth = MIN(MaxB - MinA, MaxA - MinB);
		
        if(RealLessThan(AxisDepth, *OutDepth))
        {
            *OutDepth = AxisDepth;
            *OutNormal = Axis;
        }
    }
    
    *OutDepth /= Magnitude(*OutNormal);
    *OutNormal = Normalize(*OutNormal);
    
    vec2 Direction = PolygonPos - CirclePos;
    if(Dot(Direction, *OutNormal) < 0.0f)
    {
        *OutNormal = -(*OutNormal);
    }
    
    return true;
}

bool32
CheckCollision2D(physics_world2D* World, uint32 BodyAIndex, uint32 BodyBIndex, vec2* OutNormal, real32* OutDepth)
{
	physics_body2D* A = &World->Bodies[BodyAIndex];
	physics_body2D* B = &World->Bodies[BodyBIndex];
	bool32 Result = false;
    
    if(A->Shape == CIRCLE && B->Shape == CIRCLE)
    {
        Result = IntersectCircles(vec(World->PosX[BodyAIndex], World->PosY[BodyAIndex]), A->Radius, 
                                  vec(World->PosX[BodyBIndex], World->PosY[BodyBIndex]), B->Radius, 
                                  OutNormal, OutDepth);
    }
    else if(A->Shape == BOX && B->Shape == BOX)
    {
        Result = IntersectPolygons(World, BodyAIndex, BodyBIndex,
                                   OutNormal, OutDepth);
    }
    else
    {
        // NOTE: Either one of them is box and circle
        // NOTE: Always pass the circle body in the first parameter
        
        if(A->Shape == CIRCLE)
        {
            Result = IntersectCircleAndPolygon(World, BodyAIndex, BodyBIndex,
                                               OutNormal, OutDepth);
        }
        else
        {
            Result = IntersectCircleAndPolygon(World, BodyBIndex, BodyAIndex,
                                               OutNormal, OutDepth);
            *OutNormal = -(*OutNormal);
        }
    }
    
    return Result;
}

void
ResolveCollisionWithRotation(physics_world2D* World, collision_manifold* CollisionManifold)
{
	TIMED_FUNCTION;
	
	uint32 IndexA = CollisionManifold->BodyAIndex;
	uint32 IndexB = CollisionManifold->BodyBIndex;
	physics_body2D* A = &World->Bodies[IndexA];
	physics_body2D* B = &World->Bodies[IndexB];
	
	vec2 PosA = vec(World->PosX[IndexA], World->PosY[IndexA]);
	vec2 PosB = vec(World->PosX[IndexB], World->PosY[IndexB]);
	vec2 VelA = vec(World->VelX[IndexA], World->VelY[IndexA]);
	vec2 VelB = vec(World->VelX[IndexB], World->VelY[IndexB]);
	real32 InvMassA = World->InvMass[IndexA];
	real32 InvMassB = World->InvMass[IndexB];
	real32 AngVelA = World->AngularVelocity[IndexA];
	real32 AngVelB = World->AngularVelocity[IndexB];
	
	vec2 OutNormal = CollisionManifold->OutNormal;
	real32 OutDepth = CollisionManifold->OutDepth;
	
	vec2 Contact1 = CollisionManifold->Contact1;
	vec2 Contact2 = CollisionManifold->Contact2;
	
	uint32 ContactCount = CollisionManifold->ContactCount;
	vec2 Contacts[2] = {Contact1, Contact2};
	
	real32 StaticFriction = (A->StaticFriction + B->StaticFriction) * 0.5f;
	real32 DynamicFriction = (A->DynamicFriction + B->DynamicFriction) * 0.5f;
	
	real32 e = MIN(A->Restitution, B->Restitution);
    
	vec2 RaArray[2] = {};
	vec2 RbArray[2] = {};
	vec2 Impulses[2] = {};
	real32 Jvalues[2] = {};
	
	for(uint32 i = 0;
		i < ContactCount;
		i++)
	{
		RaArray[i] = Contacts[i] - PosA;
		RbArray[i] = Contacts[i] - PosB;
		
		vec2 Ra = RaArray[i];
		vec2 Rb = RbArray[i];
		
		vec2 RaPerpendicular = vec(-Ra.y, Ra.x);
		vec2 RbPerpendicular = vec(-Rb.y, Rb.x);
		
		vec2 AngularLinearVelocityA = RaPerpendicular * AngVelA;
		vec2 AngularLinearVelocityB = RbPerpendicular * AngVelB;
		
		vec2 RelativeVelocity = (VelB + AngularLinearVelocityB) -
		(VelA + AngularLinearVelocityA);
		
		real32 ContactVelocityMag = Dot(RelativeVelocity, OutNormal);
		
		if(RealGreaterThanOrEqual(ContactVelocityMag, 0.0f))
		{
			continue;
		}
		
		real32 RaPerpendularDotNormal = Dot(RaPerpendicular, OutNormal);
		real32 RbPerpendularDotNormal = Dot(RbPerpendicular, OutNormal);
		
		real32 Denom = InvMassA + InvMassB + 
		(RaPerpendularDotNormal * RaPerpendularDotNormal) * A->InvIntertia +
		(RbPerpendularDotNormal * RbPerpendularDotNormal) * B->InvIntertia;
		
		real32 CurrentRestitution = e;
		
		// NOTE: Threshold for resting contacts
		if(RealLessThan(Abs(ContactVelocityMag), PhysicsConfig::RestingContactVelocityThreshold))
		{
			CurrentRestitution = 0.0f;
		}
		
		real32 j = -(1.0f + CurrentRestitution) * ContactVelocityMag;
		j /= Denom;
		j /= (real32) ContactCount;
		
		Jvalues[i] = j;
		Impulses[i] = OutNormal * j;
	}
	
	for(uint32 i = 0;
		i < ContactCount;
		i++)
	{
		vec2 Ra = RaArray[i];
		vec2 Rb = RbArray[i];
		
		VelA = VelA - Impulses[i] * InvMassA;
		VelB = VelB + Impulses[i] * InvMassB;
		
		AngVelA = AngVelA - Cross(Ra, Impulses[i]) * A->InvIntertia;
		AngVelB = AngVelB + Cross(Rb, Impulses[i]) * B->InvIntertia;
	}
	
	// NOTE: Clearing Impulse array before friction calculation
	for(uint32 i = 0; 
		i < ContactCount; 
		i++) 
	{
		Impulses[i] = vec(0.0f, 0.0f);
	}
	
	for(uint32 i = 0;
		i < ContactCount;
		i++)
	{
		RaArray[i] = Contacts[i] - PosA;
		RbArray[i] = Contacts[i] - PosB;
		
		vec2 Ra = RaArray[i];
		vec2 Rb = RbArray[i];
		
		vec2 RaPerpendicular = vec(-Ra.y, Ra.x);
		vec2 RbPerpendicular = vec(-Rb.y, Rb.x);
		
		vec2 AngularLinearVelocityA = RaPerpendicular * AngVelA;
		vec2 AngularLinearVelocityB = RbPerpendicular * AngVelB;
		
		vec2 RelativeVelocity = (VelB + AngularLinearVelocityB) -
		(VelA + AngularLinearVelocityA);
		
		vec2 Tangent = RelativeVelocity - Dot(RelativeVelocity, OutNormal) * OutNormal;
		if(Equals(Tangent, vec(0.0f, 0.0f)))
		{
			continue;
		}
		else
		{
			Tangent = Normalize(Tangent);
		}
		
		real32 RaPerpendularDotTangent = Dot(RaPerpendicular, Tangent);
		real32 RbPerpendularDotTangent = Dot(RbPerpendicular, Tangent);
		
		real32 Denom = InvMassA + InvMassB + 
		(RaPerpendularDotTangent * RaPerpendularDotTangent) * A->InvIntertia +
		(RbPerpendularDotTangent * RbPerpendularDotTangent) * B->InvIntertia;
		
		real32 jt = -1.0f * Dot(RelativeVelocity, Tangent);
		jt /= Denom;
		jt /= (real32) ContactCount;
		
		vec2 FrictionImpulse;
		
		real32 Sign = (jt >= 0.0f) ? 1.0f : -1.0f;
		if(Abs(jt) <= Jvalues[i] * StaticFriction)
		{
			FrictionImpulse = jt * Tangent;
		}
		else
		{
			FrictionImpulse = Sign * Jvalues[i] * Tangent * DynamicFriction;
		}
		
		Impulses[i] = FrictionImpulse;
	}
	
	for(uint32 i = 0;
		i < ContactCount;
		i++)
	{
		vec2 Ra = RaArray[i];
		vec2 Rb = RbArray[i];
		
		VelA = VelA - Impulses[i] * InvMassA;
		VelB = VelB + Impulses[i] * InvMassB;
		
		AngVelA = AngVelA - Cross(Ra, Impulses[i]) * A->InvIntertia;
		AngVelB = AngVelB + Cross(Rb, Impulses[i]) * B->InvIntertia;
	}
	
	World->VelX[IndexA] = VelA.x;
	World->VelY[IndexA] = VelA.y;
	World->VelX[IndexB] = VelB.x;
	World->VelY[IndexB] = VelB.y;
	World->AngularVelocity[IndexA] = AngVelA;
	World->AngularVelocity[IndexB] = AngVelB;
	
	A->TransformUpdateRequired = true;
	A->AabbUpdateRequired = true;
	
	B->TransformUpdateRequired = true;
	B->AabbUpdateRequired = true;
}

void
ResolveCollisionWithOutRotation(physics_world2D* World, collision_manifold* CollisionManifold)
{
	uint32 IndexA = CollisionManifold->BodyAIndex;
	uint32 IndexB = CollisionManifold->BodyBIndex;
	physics_body2D* A = &World->Bodies[IndexA];
	physics_body2D* B = &World->Bodies[IndexB];
	vec2 OutNormal = CollisionManifold->OutNormal;
	
    vec2 VelA = vec(World->VelX[IndexA], World->VelY[IndexA]);
    vec2 VelB = vec(World->VelX[IndexB], World->VelY[IndexB]);
    real32 InvMassA = World->InvMass[IndexA];
    real32 InvMassB = World->InvMass[IndexB];
    vec2 RelativeVelocity = VelB - VelA;
    real32 e = MIN(A->Restitution, B->Restitution);
    
    // NOTE: If objects are already separating, do not apply impulse
    real32 VelAlongNormal = Dot(RelativeVelocity, OutNormal);
    if(RealGreaterThanOrEqual(VelAlongNormal, 0.0f))
        return;
    
    real32 CurrentRestitution = e;
	// NOTE: Threshold for resting contacts
    if(RealLessThan(Abs(VelAlongNormal), PhysicsConfig::RestingContactVelocityThreshold))
    {
        CurrentRestitution = 0.0f;
    }
    
    real32 j = -(1.0f + CurrentRestitution) * VelAlongNormal;
    j /= InvMassA + InvMassB;
    
    // NOTE: Multiply OutNormal by scalar impulse/mass instead of dividing by a vector
    vec2 Impulse = OutNormal * j;
    VelA = VelA - Impulse * InvMassA;
    VelB = VelB + Impulse * InvMassB;
    
    World->VelX[IndexA] = VelA.x;
    World->VelY[IndexA] = VelA.y;
    World->VelX[IndexB] = VelB.x;
    World->VelY[IndexB] = VelB.y;
	
	A->TransformUpdateRequired = true;
	A->AabbUpdateRequired = true;
	
	B->TransformUpdateRequired = true;
	B->AabbUpdateRequired = true;
}

bool32 
ContainsContact(vec2* Contacts, uint32 ContactsCount, vec2 Target)
{
    for (uint32 i = 0; 
		 i < ContactsCount; 
		 i++)
    {
		vec2 C = Contacts[i];
        if (Equals(Target, C))
        {
            return true;
        }
    }
    
    return false;
}

void
CollisionResolutionBroadPhaseSIMD(physics_world2D* World)
{
    TIMED_FUNCTION;
	
	uint32 BodyCount = World->BodyCount;
	if(BodyCount < 2)
	{
		return;
	}
	
	// NOTE: Update dirty AABBs once per substep into SoA buffers
	for(uint32 i = 0; i < BodyCount; i++)
	{
		if(World->Bodies[i].AabbUpdateRequired)
		{
			GetAABBFromPhysicsBodySIMD(World, i);
		}
	}
	
	real32* MinX = World->AabbMinX;
	real32* MinY = World->AabbMinY;
	real32* MaxX = World->AabbMaxX;
	real32* MaxY = World->AabbMaxY;
	
	for(uint32 i = 0; i < BodyCount - 1; i++)
	{
		physics_body2D* BodyA = &World->Bodies[i];
		bool32 AStatic = BodyA->IsStatic;
		bool32 AInactive = (AStatic && Equals(World->AngularVelocity[i], 0.0f)) || BodyA->IsSleeping;
		
		real32 AMinXScalar = MinX[i];
		real32 AMinYScalar = MinY[i];
		real32 AMaxXScalar = MaxX[i];
		real32 AMaxYScalar = MaxY[i];
		
		f32x4 AMinX = F32x4Set1(AMinXScalar);
		f32x4 AMinY = F32x4Set1(AMinYScalar);
		f32x4 AMaxX = F32x4Set1(AMaxXScalar);
		f32x4 AMaxY = F32x4Set1(AMaxYScalar);
		
		// NOTE: Checking collisions with 4 bodies simultaneously using simd
		uint32 j = i + 1;
		for(; j + 3 < BodyCount; j += 4)
		{
			f32x4 BMaxX = F32x4LoadUnaligned(&MaxX[j]);
			f32x4 BMinX = F32x4LoadUnaligned(&MinX[j]);
			f32x4 BMaxY = F32x4LoadUnaligned(&MaxY[j]);
			f32x4 BMinY = F32x4LoadUnaligned(&MinY[j]);
			
			// NOTE:
			// Bodies overlap only if the following conditions are met,
			// 1) BMaxX > AMinX && AMaxX > BMinX
			// 2) BMaxY > AMinY && AMaxY > BMinY
			f32x4 OverlapX = F32x4And(F32x4CmpGt(BMaxX, AMinX), F32x4CmpGt(AMaxX, BMinX));
			f32x4 OverlapY = F32x4And(F32x4CmpGt(BMaxY, AMinY), F32x4CmpGt(AMaxY, BMinY));
			
			uint32 Mask = F32x4MoveMask(F32x4And(OverlapX, OverlapY));
			
			while(Mask)
			{
				uint32 Lane = FirstSetBitIndex(Mask);
				Mask &= (Mask - 1);
				
				uint32 BodyBIndex = j + Lane;
				physics_body2D* BodyB = &World->Bodies[BodyBIndex];
				bool32 BStatic = BodyB->IsStatic;
				bool32 BInactive = (BStatic && Equals(World->AngularVelocity[BodyBIndex], 0.0f)) || BodyB->IsSleeping;
				if(!(AStatic && BStatic) && !(AInactive && BInactive))
				{
					World->ContactPairs[World->ContactPairsCount++] = CreateContactPair(i, BodyBIndex);
				}
			}
		}
		
		for(; j < BodyCount; j++)
		{
			physics_body2D* BodyB = &World->Bodies[j];
			bool32 BStatic = BodyB->IsStatic;
			bool32 BInactive = (BStatic && Equals(World->AngularVelocity[j], 0.0f)) || BodyB->IsSleeping;
			if((AStatic && BStatic) || (AInactive && BInactive))
			{
				continue;
			}
			
			if(MaxX[j] > AMinXScalar && AMaxXScalar > MinX[j] &&
			   MaxY[j] > AMinYScalar && AMaxYScalar > MinY[j])
			{
				World->ContactPairs[World->ContactPairsCount++] = CreateContactPair(i, j);
			}
		}
	}
}

void
CollisionResolutionNarrowPhase(physics_world2D* World, int SolverIterations = 1)
{
	TIMED_FUNCTION;
	
	for(uint32 i = 0;
		i < World->ContactPairsCount;
		i++)
	{
		vec2 OutNormal = vec(0.0f, 0.0f);
		real32 OutDepth = 0.0f;
		
		vec2 Contact1 = vec(0.0f, 0.0f);
		vec2 Contact2 = vec(0.0f, 0.0f);
		uint32 ContactPoints = 0;
		
		uint32 BodyAIndex = World->ContactPairs[i].BodyAIndex;
		uint32 BodyBIndex = World->ContactPairs[i].BodyBIndex;
		physics_body2D* BodyA = &World->Bodies[BodyAIndex];
		physics_body2D* BodyB = &World->Bodies[BodyBIndex];
		
		if(CheckCollision2D(World, BodyAIndex, BodyBIndex, &OutNormal, &OutDepth))
		{
			BodyA->IsCollided = true;
			BodyB->IsCollided = true;
			
			if(!BodyA->IsStatic && !BodyB->IsStatic)
			{
				real32 RelVx = World->VelX[BodyBIndex] - World->VelX[BodyAIndex];
				real32 RelVy = World->VelY[BodyBIndex] - World->VelY[BodyAIndex];
				real32 RelSpeedSq = RelVx * RelVx + RelVy * RelVy;
				real32 WakeThreshSq = PhysicsConfig::WakeLinearThreshold * PhysicsConfig::WakeLinearThreshold;
				
				if(OutDepth > PhysicsConfig::WakePenetrationThreshold || RelSpeedSq > WakeThreshSq)
				{
					if(BodyA->IsSleeping)
					{
						WakeBody(World, BodyAIndex);
						WakeConnectedSleepingBodies(World, BodyAIndex);
					}
					if(BodyB->IsSleeping)
					{
						WakeBody(World, BodyBIndex);
						WakeConnectedSleepingBodies(World, BodyBIndex);
					}
				}
			}
			else if(BodyA->IsStatic && !Equals(World->AngularVelocity[BodyAIndex], 0.0f) && BodyB->IsSleeping)
			{
				WakeBody(World, BodyBIndex);
				WakeConnectedSleepingBodies(World, BodyBIndex);
			}
			else if(BodyB->IsStatic && !Equals(World->AngularVelocity[BodyBIndex], 0.0f) && BodyA->IsSleeping)
			{
				WakeBody(World, BodyAIndex);
				WakeConnectedSleepingBodies(World, BodyAIndex);
			}
			
			real32 InvMassA = World->InvMass[BodyAIndex];
			real32 InvMassB = World->InvMass[BodyBIndex];
			real32 TotalInvMass = InvMassA + InvMassB;
			if(TotalInvMass > 0.0f)
			{
				real32 CorrectionDepth = MAX(OutDepth - PhysicsConfig::PenetrationSlop, 0.0f) * PhysicsConfig::PenetrationCorrectionPercent;
				if(CorrectionDepth > 0.0f)
				{
					real32 CorrectionPerInvMass = CorrectionDepth / TotalInvMass;
					if(!BodyA->IsStatic)
					{
						World->PosX[BodyAIndex] -= OutNormal.x * CorrectionPerInvMass * InvMassA;
						World->PosY[BodyAIndex] -= OutNormal.y * CorrectionPerInvMass * InvMassA;
						BodyA->TransformUpdateRequired = true;
						BodyA->AabbUpdateRequired = true;
					}
					if(!BodyB->IsStatic)
					{
						World->PosX[BodyBIndex] += OutNormal.x * CorrectionPerInvMass * InvMassB;
						World->PosY[BodyBIndex] += OutNormal.y * CorrectionPerInvMass * InvMassB;
						BodyB->TransformUpdateRequired = true;
						BodyB->AabbUpdateRequired = true;
					}
				}
			}
			
			FindContactPointsSIMD(World, BodyAIndex, BodyBIndex, &Contact1, &Contact2, &ContactPoints);
			
			collision_manifold CollisionManifold = 
				CreateCollisionManifold(BodyAIndex, 
										BodyBIndex, 
										OutNormal, 
										OutDepth, 
										Contact1, 
										Contact2,
										ContactPoints);
			
			World->CollisionManifolds[World->CollisionManifoldsCount++] = CollisionManifold;
		}
	}
	
	
	// TODO: Remove collision manifolds array and resolve collision from contact pairs
	for(int SolverIter = 0; SolverIter < SolverIterations; SolverIter++)
	{
		for(uint32 i = 0; 
			i < World->CollisionManifoldsCount; 
			i++)
		{
			collision_manifold CollisionManifold = World->CollisionManifolds[i];
			ResolveCollisionWithRotation(World, &CollisionManifold);
		}
	}
	
#if SHOW_CONTACT_POINTS
	for(uint32 i = 0; 
		i < World->CollisionManifoldsCount; 
		i++)
	{
		collision_manifold CollisionManifold = World->CollisionManifolds[i];
		if (World->ContactPointsCount < PhysicsConfig::MaxContactPoints)
		{
			if(CollisionManifold.ContactCount > 0)
			{
				if(!ContainsContact(World->ContactPoints, World->ContactPointsCount, CollisionManifold.Contact1))
				{
					World->ContactPoints[World->ContactPointsCount++] = CollisionManifold.Contact1;
				}
				
				if(CollisionManifold.ContactCount > 1)
				{
					if(!ContainsContact(World->ContactPoints, World->ContactPointsCount, CollisionManifold.Contact2))
					{
						World->ContactPoints[World->ContactPointsCount++] = CollisionManifold.Contact2;
					}
				}
			}
		}
	}
#endif
}