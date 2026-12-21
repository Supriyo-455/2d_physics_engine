/* date = March 22nd 2026 8:57 pm */

#ifndef PHYSICS2_D_H
#define PHYSICS2_D_H

struct physics_body2D;
struct contact_pair;
struct collision_manifold;

#define MAX_BODIES 4096
#define MAX_CONTACT_PAIRS 100000
#define MAX_COLLISION_MANIFOLDS 100000
#define MAX_CONTACT_POINTS 100000
#define MAX_CACHED_AABB 1000

struct
physics_world2D
{
	physics_body2D* Bodies;
	uint32 BodyCount;
	
	// NOTE: SoA AABB buffers (16-byte aligned for 4-wide SIMD broadphase)
	real32* AabbMinX;
	real32* AabbMinY;
	real32* AabbMaxX;
	real32* AabbMaxY;
	
	// TODO: Store contact pairs data in physics body itself, not in world
	contact_pair* ContactPairs;
	uint32 ContactPairsCount;
	
	// TODO: Store collision manifold in physics body itself, not in world
	collision_manifold* CollisionManifolds;
	uint32 CollisionManifoldsCount;
	
	// TODO: Store Contact points in physics body itself, not in world
	vec2* ContactPoints;
	uint32 ContactPointsCount;
	
	inline local_persist const real32 ForceMultiplier = 10000.0f;
    
	inline local_persist const int MaxIteration = 128;
	inline local_persist const int MinIteration = 1;
	
    // NOTE: Gravity unit - meter/sec^2
    inline local_persist const vec2 Gravity = vec(0.0f, 9.81f);
    
    // NOTE: Size unit - meter^2
    inline local_persist const real32 MinBodySize = 0.01f * 0.01f;
    inline local_persist const real32 MaxBodySize = 1000.0f * 1000.0f;
    
    // NOTE: Density unit - gm/cm^3
    inline local_persist const real32 MinDensity = 0.5f;
    inline local_persist const real32 MaxDensity = 21.4f;
};

#endif //PHYSICS2_D_H
