/* date = September 14th 2026 2:20 pm */

#ifndef PHYSICS_BODY_H
#define PHYSICS_BODY_H

enum
shape
{
    CIRCLE = 0,
    BOX = 1
};

struct
AABB
{
	vec2 Max;
	vec2 Min;
};

// TODO: Cache AABB information?
// TODO: Abstract out related data, optimize the fat struct
struct
physics_body2D
{
	shape Shape;
    
    // NOTE: This informations will change based on shape
    real32 Radius;
    real32 Width;
    real32 Height;
    
    // NOTE: For now we only supporting boxes
    alignas(16) real32 Vx[4];
    alignas(16) real32 Vy[4];
    alignas(16) real32 TransformedX[4];
    alignas(16) real32 TransformedY[4];
	
    bool32 TransformUpdateRequired;
    
    // NOTE: 2 triangles, each has 3 vertices
    int Triangles[6];
	
	vec2 LinearVelocity;
    vec2 Position;
    
    real32 Angle;
    real32 AngularVelocity;
    
    real32 Mass;
    real32 InvMass;
    real32 Density;
    real32 Restitution;
    real32 Area;
    real32 StaticFriction;
	real32 DynamicFriction;
	
    vec2 Force;
    real32 Inertia;
	real32 InvIntertia;
	
	AABB Aabb;
	bool32 AabbUpdateRequired;
	
    bool32 IsStatic;
    bool32 IsCollided;
};

#endif //PHYSICS_BODY_H
