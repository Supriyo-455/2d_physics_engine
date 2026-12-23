/* date = September 14th 2026 8:45 pm */

#ifndef COLLISION_2D_H
#define COLLISION_2D_H

struct
collision_manifold
{
	uint32 BodyAIndex;
	uint32 BodyBIndex;
	
	vec2 OutNormal;
	real32 OutDepth;
	
	vec2 Contact1;
	vec2 Contact2;
	
	uint32 ContactCount;
};

struct
contact_pair
{
	uint32 BodyAIndex;
	uint32 BodyBIndex;
};


#endif //COLLISION_2D_H
