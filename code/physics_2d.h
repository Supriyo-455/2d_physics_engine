/* date = March 22nd 2026 8:57 pm */

#ifndef PHYSICS2_D_H
#define PHYSICS2_D_H

#include "config.h"

struct physics_body2D;
struct contact_pair;
struct collision_manifold;

struct
physics_world2D
{
	physics_body2D* Bodies;
	uint32 BodyCount;
	
	// NOTE: SoA integration buffers (16-byte aligned for 4-wide SIMD integration)
	real32* PosX;
	real32* PosY;
	real32* VelX;
	real32* VelY;
	real32* ForceX;
	real32* ForceY;
	real32* InvMass;
	real32* Angle;
	real32* AngularVelocity;
	real32* Awake;
	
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
	
	inline local_persist const real32 ForceMultiplier = PhysicsConfig::ForceMultiplier;
    
    // NOTE: Gravity unit - meter/sec^2
    inline local_persist const vec2 Gravity = vec(PhysicsConfig::GravityX, PhysicsConfig::GravityY);
    
    // NOTE: Size unit - meter^2
    inline local_persist const real32 MinBodySize = PhysicsConfig::MinBodySize;
    inline local_persist const real32 MaxBodySize = PhysicsConfig::MaxBodySize;
    
    // NOTE: Density unit - gm/cm^3
    inline local_persist const real32 MinDensity = PhysicsConfig::MinDensity;
    inline local_persist const real32 MaxDensity = PhysicsConfig::MaxDensity;
};

#endif //PHYSICS2_D_H
