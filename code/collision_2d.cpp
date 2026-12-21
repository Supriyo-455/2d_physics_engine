collision_manifold
CreateCollisionManifold(physics_body2D* A, 
						physics_body2D* B, 
						vec2 OutNormal, 
						real32 OutDepth, 
						vec2 Contact1, 
						vec2 Contact2, 
						uint32 ContactCount)
{
	collision_manifold CollisionManifold = {};
	
	CollisionManifold.BodyA = A;
	CollisionManifold.BodyB = B;
	CollisionManifold.OutNormal = OutNormal;
	CollisionManifold.OutDepth = OutDepth;
	CollisionManifold.Contact1 = Contact1;
	CollisionManifold.Contact2 = Contact2;
	CollisionManifold.ContactCount = ContactCount;
	
	return CollisionManifold;
}

contact_pair
CreateContactPair(physics_body2D* BodyA, physics_body2D* BodyB)
{
	contact_pair Pair = {};
	
	Pair.BodyA = BodyA;
	Pair.BodyB = BodyB;
	
	return Pair;
}

// TODO: SIMD, change AABB individual to simd
bool32
IntersectAABBs(AABB BodyA_AABB, AABB BodyB_AABB)
{
	TIMED_FUNCTION;
	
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
	TIMED_FUNCTION;
	
	vec2 AB = LineSegB - LineSegA;
	vec2 AP = P - LineSegA;
	
	real32 DistSq = Dot(AB, AB);
	real32 Proj = Dot(AB, AP);
	
	real32 D = Proj / DistSq;
	
	// TODO: Create a function to compare real values
	if(D <= 0.0f)
	{
		*ClosestPoint = LineSegA;
	}
	// TODO: Create a function to compare real values
	else if(D >= 1.0f)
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
void
FindContactPointsCircleAndPolygon(vec2 CircleCenter, 
								  real32 CircleRadius, 
								  vec2 PolygonCenter, 
								  const real32* PolygonVertsX, 
								  const real32* PolygonVertsY, 
								  int PolygonVerticesCount,
								  vec2* ContactPoint)
{
    TIMED_FUNCTION;
    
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
		
		// TODO: Create a function to compare real values
		if(Distance < MinDistance)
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
	TIMED_BLOCK(ContactPointsFindingBetweenCircles);
    
    vec2 A2B = CenterB - CenterA;
	vec2 Direction = Normalize(A2B);
	*ContactPoint = CenterA + Direction * RadiusA;
}

// TODO: SIMD, Contact Point Search for Boxes (4 Edges Simultaneously)
void
FindContactPointsBoxes(const real32* VerticesAX, 
					   const real32* VerticesAY, 
					   int VerticesACount,
					   const real32* VerticesBX, 
					   const real32* VerticesBY, 
					   int VerticesBCount,
					   vec2* Contact1,
					   vec2* Contact2,
					   uint32* ContactCount)
{
    TIMED_FUNCTION;
	
	real32 MinDistance = FLT_MAX;
	real32 Distance;
	vec2 ClosestPoint = vec(0.0f, 0.0f);
	
	for(int i = 0; 
		i < VerticesACount;
		i++)
	{
		vec2 Point = vec(VerticesAX[i], VerticesAY[i]);
		for(int j = 0; 
			j < VerticesBCount; 
			j++)
		{
			int Next = (j + 1) % VerticesBCount;
			vec2 A = vec(VerticesBX[j], VerticesBY[j]);
			vec2 B = vec(VerticesBX[Next], VerticesBY[Next]);
			
			FindClosestPointAndMinDistanceFromALineSegment(A, B, Point, 
														   &Distance, 
														   &ClosestPoint);
			// TODO: Create a function to compare real values
			if(MinDistance == Distance)
			{
				if(!Equals(*Contact1, ClosestPoint))
				{
					*ContactCount = 2;
					
					Contact2->x = ClosestPoint.x;
					Contact2->y = ClosestPoint.y;
				}
			}
			
			// TODO: Create a function to compare real values
			else if(MinDistance > Distance)
			{
				MinDistance = Distance;
				
				*ContactCount = 1;
				
				Contact1->x = ClosestPoint.x;
				Contact1->y = ClosestPoint.y;
			}
		}
	}
	
	for(int i = 0; 
		i < VerticesBCount; 
		i++)
	{
		vec2 Point = vec(VerticesBX[i], VerticesBY[i]);
		for(int j = 0; 
			j < VerticesACount; 
			j++)
		{
			int Next = (j + 1) % VerticesACount;
			vec2 A = vec(VerticesAX[j], VerticesAY[j]);
			vec2 B = vec(VerticesAX[Next], VerticesAY[Next]);
			
			FindClosestPointAndMinDistanceFromALineSegment(A, B, Point, 
														   &Distance, 
														   &ClosestPoint);
			
			// TODO: Create a function to compare real values
			if(MinDistance == Distance)
			{
				if(!Equals(*Contact1, ClosestPoint))
				{
					*ContactCount = 2;
					
					Contact2->x = ClosestPoint.x;
					Contact2->y = ClosestPoint.y;
				}
			}
			
			// TODO: Create a function to compare real values
			else if(MinDistance > Distance)
			{
				MinDistance = Distance;
				
				*ContactCount = 1;
				
				Contact1->x = ClosestPoint.x;
				Contact1->y = ClosestPoint.y;
			}
		}
	}
}

void
FindContactPoints(physics_body2D* BodyA, physics_body2D* BodyB, 
				  vec2* Contact1, vec2* Contact2, uint32* ContactPoints)
{
	TIMED_FUNCTION;
	
	*Contact1 = vec(0.0f, 0.0f);
	*Contact2 = vec(0.0f, 0.0f);
	*ContactPoints = 0;
	
	if(BodyA->Shape == CIRCLE && BodyB->Shape == CIRCLE)
    {
		FindContactPointsCircles(BodyA->Position, BodyA->Radius, 
								 BodyB->Position, BodyB->Radius, 
								 Contact1);
		*ContactPoints = 1;
	}
    else if(BodyA->Shape == BOX && BodyB->Shape == BOX)
    {
		UpdateTransformedVerticesSIMD(BodyA);
		int VerticesACount = ARRAY_COUNT(BodyA->Vx);
		
		UpdateTransformedVerticesSIMD(BodyB);
		int VerticesBCount = ARRAY_COUNT(BodyB->Vx);
		
		FindContactPointsBoxes(BodyA->TransformedX,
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
			UpdateTransformedVerticesSIMD(BodyB);
			int PolygonVertsCount = ARRAY_COUNT(BodyB->Vx);
			
			FindContactPointsCircleAndPolygon(BodyA->Position,
											  BodyA->Radius, 
											  BodyB->Position, 
											  BodyB->TransformedX,
											  BodyB->TransformedY,
											  PolygonVertsCount,
											  Contact1);
			*ContactPoints = 1;
		}
        else
        {
			UpdateTransformedVerticesSIMD(BodyA);
			int PolygonVertsCount = ARRAY_COUNT(BodyA->Vx);
			
			FindContactPointsCircleAndPolygon(BodyB->Position,
											  BodyB->Radius, 
											  BodyA->Position, 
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
    TIMED_FUNCTION;
	
	*OutNormal = vec(0.0f, 0.0f);
    *OutDepth = 0.0f;
    
    real32 distance = Distance(CenterA, CenterB);
    real32 Radii = RadiusA + RadiusB;
    
	// TODO: Create a function to compare real values
    if(distance >= Radii)
    {
        return false;
    }
    
    *OutNormal = Normalize(CenterB - CenterA);
    *OutDepth = Radii - distance;
    
    return true;
}

bool32
IntersectPolygons(physics_body2D* BodyA, physics_body2D* BodyB,
                  vec2* OutNormal, real32* OutDepth)
{
    TIMED_FUNCTION;
	
	*OutNormal = vec(0.0f, 0.0f);
    *OutDepth = FLT_MAX;
    
    UpdateTransformedVerticesSIMD(BodyA);
    UpdateTransformedVerticesSIMD(BodyB);
    
    int VertsCountA = ARRAY_COUNT(BodyA->Vx);
    int VertsCountB = ARRAY_COUNT(BodyB->Vx);
    
    for(int i = 0; 
		i < VertsCountA; 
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
		
		// TODO: Create a function to compare real values
        if(AxisDepth < *OutDepth)
        {
            *OutDepth = AxisDepth;
            *OutNormal = Axis;
        }
    }
    
    for(int i = 0; 
		i < VertsCountB; 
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
		
		// TODO: Create a function to compare real values
        if(AxisDepth < *OutDepth)
        {
            *OutDepth = AxisDepth;
            *OutNormal = Axis;
        }
    }
    
    *OutDepth /= Magnitude(*OutNormal);
    *OutNormal = Normalize(*OutNormal);
    
    vec2 Direction = BodyB->Position - BodyA->Position;
    if(Dot(Direction, *OutNormal) < 0.0f)
    {
        *OutNormal = -(*OutNormal);
    }
    
    return true;
}

bool32
IntersectCircleAndPolygon(physics_body2D* Circle, physics_body2D* Polygon, 
                          vec2* OutNormal, real32* OutDepth)
{
    TIMED_FUNCTION;
	
	Assert(Circle->Shape == CIRCLE);
    Assert(Polygon->Shape != CIRCLE);
    
    *OutNormal = vec(0.0f, 0.0f);
    *OutDepth = FLT_MAX;
    
    UpdateTransformedVerticesSIMD(Polygon);
    int PolygonVertsCount = ARRAY_COUNT(Polygon->Vx);
    
    for(int i = 0; 
		i < PolygonVertsCount; 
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
        ProjectCircle(Circle->Position, Circle->Radius, Axis, &MinB, &MaxB);
        
        if(MinA >= MaxB || MinB >= MaxA)
            return false;
        
        AxisDepth = MIN(MaxB - MinA, MaxA - MinB);
		
		// TODO: Create a function to compare real values
        if(AxisDepth < *OutDepth)
        {
            *OutDepth = AxisDepth;
            *OutNormal = Axis;
        }
    }
    
    {
        int ClosestPointIndex = FindClosestVertexOnPolygon(Circle->Position, 
														   Polygon->TransformedX,
														   Polygon->TransformedY,
														   PolygonVertsCount);
        vec2 ClosestPoint = vec(Polygon->TransformedX[ClosestPointIndex],
                                Polygon->TransformedY[ClosestPointIndex]);
        
        vec2 Axis = vec(0.0f, 0.0f);
        real32 AxisDepth = 0.0f;
        real32 MinA, MaxA, MinB, MaxB;
        
        Axis = ClosestPoint - Circle->Position;
        Axis = Normalize(Axis);
        
        ProjectBoxVerticesSIMD(Polygon, Axis, &MinA, &MaxA);
        ProjectCircle(Circle->Position, Circle->Radius, Axis, &MinB, &MaxB);
        
        if(MinA >= MaxB || MinB >= MaxA)
            return false;
        
        AxisDepth = MIN(MaxB - MinA, MaxA - MinB);
		
		// TODO: Create a function to compare real values
        if(AxisDepth < *OutDepth)
        {
            *OutDepth = AxisDepth;
            *OutNormal = Axis;
        }
    }
    
    *OutDepth /= Magnitude(*OutNormal);
    *OutNormal = Normalize(*OutNormal);
    
    vec2 Direction = Polygon->Position - Circle->Position;
    if(Dot(Direction, *OutNormal) < 0.0f)
    {
        *OutNormal = -(*OutNormal);
    }
    
    return true;
}

bool32
CheckCollision2D(physics_body2D* A, physics_body2D* B, vec2* OutNormal, real32* OutDepth)
{
    TIMED_FUNCTION;
	
	bool32 Result = false;
    
    if(A->Shape == CIRCLE && B->Shape == CIRCLE)
    {
        Result = IntersectCircles(A->Position, A->Radius, 
                                  B->Position, B->Radius, 
                                  OutNormal, OutDepth);
    }
    else if(A->Shape == BOX && B->Shape == BOX)
    {
        Result = IntersectPolygons(A, B,
                                   OutNormal, OutDepth);
    }
    else
    {
        // NOTE: Either one of them is box and circle
        // NOTE: Always pass the circle body in the first parameter
        
        if(A->Shape == CIRCLE)
        {
            Result = IntersectCircleAndPolygon(A, B,
                                               OutNormal, OutDepth);
        }
        else
        {
            Result = IntersectCircleAndPolygon(B, A,
                                               OutNormal, OutDepth);
            *OutNormal = -(*OutNormal);
        }
    }
    
    return Result;
}

void
ResolveCollisionWithRotation(collision_manifold* CollisionManifold)
{
	TIMED_FUNCTION;
	
	physics_body2D* A = CollisionManifold->BodyA;
	physics_body2D* B = CollisionManifold->BodyB;
	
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
		RaArray[i] = Contacts[i] - A->Position;
		RbArray[i]= Contacts[i] - B->Position;
		
		vec2 Ra = RaArray[i];
		vec2 Rb = RbArray[i];
		
		vec2 RaPerpendicular = vec(-Ra.y, Ra.x);
		vec2 RbPerpendicular = vec(-Rb.y, Rb.x);
		
		vec2 AngularLinearVelocityA = RaPerpendicular * A->AngularVelocity;
		vec2 AngularLinearVelocityB = RbPerpendicular * B->AngularVelocity;
		
		vec2 RelativeVelocity = (B->LinearVelocity + AngularLinearVelocityB) -
		(A->LinearVelocity + AngularLinearVelocityA);
		
		real32 ContactVelocityMag = Dot(RelativeVelocity, OutNormal);
		
		// TODO: Create a function to compare real values
		if(ContactVelocityMag > 0.0f)
		{
			continue;
		}
		
		real32 RaPerpendularDotNormal = Dot(RaPerpendicular, OutNormal);
		real32 RbPerpendularDotNormal = Dot(RbPerpendicular, OutNormal);
		
		real32 Denom = A->InvMass + B->InvMass + 
		(RaPerpendularDotNormal * RaPerpendularDotNormal) * A->InvIntertia +
		(RbPerpendularDotNormal * RbPerpendularDotNormal) * B->InvIntertia;
		
		real32 CurrentRestitution = e;
		
		// NOTE: Threshold for resting contacts
		// TODO: Create a function to compare real values
		if(Abs(ContactVelocityMag) < 200.0f)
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
		
		A->LinearVelocity = A->LinearVelocity - Impulses[i] * A->InvMass;
		B->LinearVelocity = B->LinearVelocity + Impulses[i] * B->InvMass;
		
		A->AngularVelocity = A->AngularVelocity - Cross(Ra, Impulses[i]) * A->InvIntertia;
		B->AngularVelocity = B->AngularVelocity + Cross(Rb, Impulses[i]) * B->InvIntertia;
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
		RaArray[i] = Contacts[i] - A->Position;
		RbArray[i]= Contacts[i] - B->Position;
		
		vec2 Ra = RaArray[i];
		vec2 Rb = RbArray[i];
		
		vec2 RaPerpendicular = vec(-Ra.y, Ra.x);
		vec2 RbPerpendicular = vec(-Rb.y, Rb.x);
		
		vec2 AngularLinearVelocityA = RaPerpendicular * A->AngularVelocity;
		vec2 AngularLinearVelocityB = RbPerpendicular * B->AngularVelocity;
		
		vec2 RelativeVelocity = (B->LinearVelocity + AngularLinearVelocityB) -
		(A->LinearVelocity + AngularLinearVelocityA);
		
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
		
		real32 Denom = A->InvMass + B->InvMass + 
		(RaPerpendularDotTangent * RaPerpendularDotTangent) * A->InvIntertia +
		(RbPerpendularDotTangent * RbPerpendularDotTangent) * B->InvIntertia;
		
		real32 jt = -1.0f * Dot(RelativeVelocity, Tangent);
		jt /= Denom;
		jt /= (real32) ContactCount;
		
		vec2 FrictionImpulse;
		
		if(Abs(jt) <= Jvalues[i] * StaticFriction)
		{
			FrictionImpulse = jt * Tangent;
		}
		else
		{
			FrictionImpulse = -Jvalues[i] * Tangent * DynamicFriction;
		}
		
		Impulses[i] = FrictionImpulse;
	}
	
	for(uint32 i = 0;
		i < ContactCount;
		i++)
	{
		vec2 Ra = RaArray[i];
		vec2 Rb = RbArray[i];
		
		A->LinearVelocity = A->LinearVelocity - Impulses[i] * A->InvMass;
		B->LinearVelocity = B->LinearVelocity + Impulses[i] * B->InvMass;
		
		A->AngularVelocity = A->AngularVelocity - Cross(Ra, Impulses[i]) * A->InvIntertia;
		B->AngularVelocity = B->AngularVelocity + Cross(Rb, Impulses[i]) * B->InvIntertia;
	}
	
	A->TransformUpdateRequired = true;
	A->AabbUpdateRequired = true;
	
	B->TransformUpdateRequired = true;
	B->AabbUpdateRequired = true;
}

void
ResolveCollisionWithOutRotation(collision_manifold* CollisionManifold)
{
	TIMED_FUNCTION;
	
	physics_body2D* A = CollisionManifold->BodyA;
	physics_body2D* B = CollisionManifold->BodyB;
	vec2 OutNormal = CollisionManifold->OutNormal;
	
    vec2 RelativeVelocity = B->LinearVelocity - A->LinearVelocity;
    real32 e = MIN(A->Restitution, B->Restitution);
    
    // NOTE: If objects are already separating, do not apply impulse
    real32 VelAlongNormal = Dot(RelativeVelocity, OutNormal);
	// TODO: Create a function to compare real values
    if (VelAlongNormal > 0.0f)
        return;
    
    real32 CurrentRestitution = e;
	// NOTE: Threshold for resting contacts
    if(Abs(VelAlongNormal) < 200.0f)
    {
        CurrentRestitution = 0.0f;
    }
    
    real32 j = -(1.0f + CurrentRestitution) * VelAlongNormal;
    j /= A->InvMass + B->InvMass;
    
    // Multiply OutNormal by scalar impulse/mass instead of dividing by a vector
    vec2 Impulse = OutNormal * j;
    A->LinearVelocity = A->LinearVelocity - Impulse * A->InvMass;
    B->LinearVelocity = B->LinearVelocity + Impulse * B->InvMass;
	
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
CollisionResolutionBroadPhaseSCALAR(physics_world2D* World)
{
    uint32 BodyCount = World->BodyCount;
    if(BodyCount < 2)
    {
        return;
    }
	
    // NOTE: 
	// STEP 1: Compute each moved/rotated body's AABB ONCE,
    // and store its 4 edges into flat arrays.
    for(uint32 i = 0; i < BodyCount; i++)
    {
        physics_body2D* Body = &World->Bodies[i];
        if(Body->AabbUpdateRequired)
        {
            AABB Box = GetAABBFromPhysicsBodySCALAR(Body);
            World->AabbMinX[i] = Box.Min.x;
            World->AabbMinY[i] = Box.Min.y;
            World->AabbMaxX[i] = Box.Max.x;
            World->AabbMaxY[i] = Box.Max.y;
        }
    }
	
    // NOTE: 
	// STEP 2: Compare every pair (i, j) with j > i.
    for(uint32 i = 0; i < BodyCount - 1; i++)
    {
        physics_body2D* BodyA = &World->Bodies[i];
        bool32 AStatic = BodyA->IsStatic;
		
        real32 AMinX = World->AabbMinX[i];
        real32 AMinY = World->AabbMinY[i];
        real32 AMaxX = World->AabbMaxX[i];
        real32 AMaxY = World->AabbMaxY[i];
		
        for(uint32 j = i + 1; j < BodyCount; j++)
        {
            real32 BMaxX = World->AabbMaxX[j];
            real32 BMinX = World->AabbMinX[j];
            real32 BMaxY = World->AabbMaxY[j];
            real32 BMinY = World->AabbMinY[j];
			
            // NOTE: Overlap check (opposite of IntersectAABBs's "separated" check)
            bool32 OverlapX = (BMaxX > AMinX) && (AMaxX > BMinX);
            bool32 OverlapY = (BMaxY > AMinY) && (AMaxY > BMinY);
			
            if(OverlapX && OverlapY)
            {
                physics_body2D* BodyB = &World->Bodies[j];
                if(!(AStatic && BodyB->IsStatic))
                {
                    World->ContactPairs[World->ContactPairsCount++] = CreateContactPair(BodyA, BodyB);
                }
            }
        }
    }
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
		physics_body2D* Body = &World->Bodies[i];
		if(Body->AabbUpdateRequired)
		{
			AABB Box = GetAABBFromPhysicsBodySIMD(Body);
			World->AabbMinX[i] = Box.Min.x;
			World->AabbMinY[i] = Box.Min.y;
			World->AabbMaxX[i] = Box.Max.x;
			World->AabbMaxY[i] = Box.Max.y;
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
				
				physics_body2D* BodyB = &World->Bodies[j + Lane];
				if(!(AStatic && BodyB->IsStatic))
				{
					World->ContactPairs[World->ContactPairsCount++] = CreateContactPair(BodyA, BodyB);
				}
			}
		}
		
		for(; j < BodyCount; j++)
		{
			physics_body2D* BodyB = &World->Bodies[j];
			if(AStatic && BodyB->IsStatic)
			{
				continue;
			}
			
			if(MaxX[j] > AMinXScalar && AMaxXScalar > MinX[j] &&
			   MaxY[j] > AMinYScalar && AMaxYScalar > MinY[j])
			{
				World->ContactPairs[World->ContactPairsCount++] = CreateContactPair(BodyA, BodyB);
			}
		}
	}
}

void
CollisionResolutionNarrowPhase(physics_world2D* World)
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
		
		physics_body2D* BodyA = World->ContactPairs[i].BodyA;
		physics_body2D* BodyB = World->ContactPairs[i].BodyB;
		
		if(CheckCollision2D(BodyA, BodyB, &OutNormal, &OutDepth))
		{
			BodyA->IsCollided = true;
			BodyB->IsCollided = true;
			
			// NOTE: Compress this code
			if(BodyA->IsStatic)
			{
				BodyB->Position = BodyB->Position + OutNormal * (OutDepth);
			}
			else if(BodyB->IsStatic)
			{
				BodyA->Position = BodyA->Position - OutNormal * (OutDepth);
			}
			else
			{
				BodyA->Position = BodyA->Position - (OutNormal * (OutDepth * 0.5f));
				BodyB->Position = BodyB->Position + (OutNormal * (OutDepth * 0.5f));
			}
			
			FindContactPoints(BodyA, BodyB, &Contact1, &Contact2, &ContactPoints);
			
			collision_manifold CollisionManifold = 
				CreateCollisionManifold(BodyA, 
										BodyB, 
										OutNormal, 
										OutDepth, 
										Contact1, 
										Contact2,
										ContactPoints);
			
			World->CollisionManifolds[World->CollisionManifoldsCount++] = CollisionManifold;
		}
	}
	
	
	// TODO: Remove collision manifolds array and resolve collision from contact pairs
	for(uint32 i = 0; 
		i < World->CollisionManifoldsCount; 
		i++)
	{
		
		collision_manifold CollisionManifold = World->CollisionManifolds[i];
		ResolveCollisionWithRotation(&CollisionManifold);
		
#if SHOW_CONTACT_POINTS
		if (World->ContactPointsCount < MAX_CONTACT_POINTS)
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
						
						World->ContactPoints[World->ContactPointsCount++]  = CollisionManifold.Contact2;
					}
				}
			}
		}
#endif
	}
}