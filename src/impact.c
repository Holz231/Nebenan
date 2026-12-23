// SPDX-License-Identifier: MIT

// The impact pipeline:
//  1. query the chunks overlapping the damage sphere
//  2. refine large chunks with a Voronoi fracture concentrated at the impact, on the workers, while the calling thread
//     brings the rubble in reach back to life
//  3. damage the bonds near the impact, broken bonds disconnect chunks
//  4. split actors into rigid islands, islands without an anchor become dynamic bodies
//  5. commit shape changes to Box3D and set the velocities of the new bodies

#include "fracture.h"
#include "world.h"

#include <float.h>

// The overlaps of the candidates that could be refined are estimated on the workers from this many on. One takes about
// 3 us, waking the workers costs more for fewer.
#define NB_PARALLEL_OVERLAPS 32

// From this many chunks in reach on, they are sorted a byte at a time and the frame of an actor is looked up in a table.
// Fewer are sorted and searched faster one after the other.
#define NB_MANY_CHUNKS 64

// A contact lies on the surface of the chunk it pushes, within this distance in meters
#define NB_PUSH_REACH 0.05f

// The sites of a fracture keep this much of a fragment from each other, and a quarter of it from the faces of the chunk,
// see nbGenerateSites
#define NB_SITE_SPACING 0.45f

typedef struct nbImpactFrame
{
	int actorIndex;
	b3Vec3 localPoint;
	b3Vec3 localDirection;
} nbImpactFrame;

// A face pair where a refined parent touched a bonded neighbor
typedef struct nbInterface
{
	int neighborIndex;
	int neighborFace;
	b3Plane parentPlane;
	float healthFraction;
} nbInterface;

typedef struct nbQueryContext
{
	nbWorld* world;
	int destructibleIndex;
	int actorIndex;
} nbQueryContext;

static bool nbQueryCallback( b3ShapeId shapeId, void* context )
{
	nbQueryContext* queryContext = context;
	nbWorld* world = queryContext->world;
	int chunkIndex = nbFindChunkFromShape( world, shapeId );
	if ( chunkIndex == NB_NULL_INDEX )
	{
		return true;
	}

	nbChunk* chunk = world->chunks.data + chunkIndex;
	if ( queryContext->destructibleIndex != NB_NULL_INDEX && chunk->destructibleIndex != queryContext->destructibleIndex )
	{
		return true;
	}

	if ( queryContext->actorIndex != NB_NULL_INDEX && chunk->actorIndex != queryContext->actorIndex )
	{
		return true;
	}

	nbArray_Push( world->scratchList, chunkIndex );
	return true;
}

// Sort indices, which are never negative
static void nbSortInts( nbArena* arena, int* values, int count )
{
	if ( count >= NB_MANY_CHUNKS )
	{
		// Four passes, so the last one ends in the array it began in
		int* from = values;
		int* to = nbArena_AllocArray( arena, int, count );
		for ( int shift = 0; shift < 32; shift += 8 )
		{
			int starts[257] = { 0 };
			for ( int i = 0; i < count; ++i )
			{
				starts[( ( from[i] >> shift ) & 0xff ) + 1] += 1;
			}
			for ( int d = 0; d < 256; ++d )
			{
				starts[d + 1] += starts[d];
			}
			for ( int i = 0; i < count; ++i )
			{
				to[starts[( from[i] >> shift ) & 0xff]++] = from[i];
			}
			int* swap = from;
			from = to;
			to = swap;
		}
		return;
	}

	for ( int i = 1; i < count; ++i )
	{
		int key = values[i];
		int j = i - 1;
		while ( j >= 0 && values[j] > key )
		{
			values[j + 1] = values[j];
			j -= 1;
		}
		values[j + 1] = key;
	}
}

// The frame of an actor, NULL if the impact does not reach it. With places, the index of the frame of each of the first
// placeCount actors or NB_NULL_INDEX.
static const nbImpactFrame* nbFindFrame( const nbImpactFrame* frames, int count, const int* places, int placeCount,
										 int actorIndex )
{
	if ( places != NULL )
	{
		int place = 0 <= actorIndex && actorIndex < placeCount ? places[actorIndex] : NB_NULL_INDEX;
		return place == NB_NULL_INDEX ? NULL : frames + place;
	}

	for ( int i = 0; i < count; ++i )
	{
		if ( frames[i].actorIndex == actorIndex )
		{
			return frames + i;
		}
	}
	return NULL;
}

// What a worker needs to draw the sites of a refine job
typedef struct nbRefinePrep
{
	// The parent in the frame of its chunk, moved to the frame of the job before the sites are drawn
	nbPoly* parent;
	nbSiteParams params;
	nbRandom rng;
	b3Vec3* sites;
} nbRefinePrep;

typedef struct nbRefineTask
{
	nbFractureJob* jobs;
	nbRefinePrep* preps;
} nbRefineTask;

// Set up the fracture of one chunk into Voronoi cells concentrated at the impact. The random stream of every job is
// taken here, in a fixed order, so the fracture pattern does not depend on the workers that draw the sites and compute
// the cells. The parent is the chunk as a polyhedron in its own frame.
static void nbPrepareRefine( nbWorld* world, int chunkIndex, nbPoly* parent, b3Vec3 localPoint, float radius, int innerCount,
							 nbFractureJob* job, nbRefinePrep* prep )
{
	nbChunk* chunk = world->chunks.data + chunkIndex;
	nbDestructible* destructible = world->destructibles.data + chunk->destructibleIndex;
	const nbMaterial* material = destructible->materials + chunk->materialIndex;
	const nbShape* parentShape = chunk->shape;

	// The working polyhedron is centered for precision
	b3Vec3 origin = parentShape->centroid;

	uint64_t stream = nbHashSeed( destructible->fractureCounter, ( (uint64_t)chunkIndex << 16 ) | chunk->generation );
	destructible->fractureCounter += 1;

	float fragmentSize = nbGetFragmentSize( world, material );
	int ringCount = innerCount / 3;
	ringCount = ringCount < 4 ? 4 : ( ringCount > 24 ? 24 : ringCount );

	// Far pieces are cut to about three damage radii
	b3Vec3 extent = b3Sub( parentShape->bounds.upperBound, parentShape->bounds.lowerBound );
	float outerSize = b3MaxFloat( 3.0f * radius, 4.0f * fragmentSize );
	int nx = (int)( extent.x / outerSize ) + 1;
	int ny = (int)( extent.y / outerSize ) + 1;
	int nz = (int)( extent.z / outerSize ) + 1;
	int outerCount = nx * ny * nz - 1;
	outerCount = outerCount > 32 ? 32 : outerCount;

	int capacity = innerCount + ringCount + outerCount;
	*prep = (nbRefinePrep){
		.parent = parent,
		.params = {
			.center = b3Sub( localPoint, origin ),
			.radius = radius,
			.innerCount = innerCount,
			.ringCount = ringCount,
			.outerCount = outerCount,
			.minSpacing = NB_SITE_SPACING * fragmentSize,
		},
		.rng = nbMakeRandom( destructible->seed, stream ),
		.sites = nbArena_AllocArray( &world->arena, b3Vec3, capacity ),
	};

	*job = (nbFractureJob){
		.parent = parent,
		.sites = prep->sites,
		.siteCount = capacity,
		.origin = origin,
		.interiorMaterial = chunk->interiorMaterial,
		.tolerance = 1.0e-6f + 2.0e-6f * parentShape->radius,
		.minVolume = material->minFragmentVolume,
		.buildHulls = true,
		.bondMoments = destructible->bondMoments,
	};
}

// Draw the sites of a refine job on a worker
static void nbDrawRefineSites( void* context, int jobIndex )
{
	nbRefineTask* task = context;
	nbFractureJob* job = task->jobs + jobIndex;
	nbRefinePrep* prep = task->preps + jobIndex;
	nbPoly_Translate( prep->parent, b3Neg( job->origin ) );
	job->siteCount = nbGenerateSites( prep->parent, &prep->params, &prep->rng, prep->sites, job->siteCount );
}

// The rubble in reach of an impact that the impact moves comes back to life, see nbThawRubble. A collision only wakes the
// rubble it hit. Nothing the fracture reads depends on it, so it runs on the calling thread while the workers compute
// the cells.
typedef struct nbImpactThaw
{
	nbWorld* world;
	b3AABB box;
	float ejectSpeed;
	int actorFilter;
	bool done;
} nbImpactThaw;

static void nbThawImpactRubble( void* context )
{
	nbImpactThaw* thaw = context;
	if ( thaw->done )
	{
		return;
	}
	thaw->done = true;

	nbWorld* world = thaw->world;
	if ( thaw->actorFilter == NB_NULL_INDEX )
	{
		nbThawRubble( world, thaw->box, thaw->ejectSpeed );
	}
	else if ( world->actors.data[thaw->actorFilter].isRubble &&
			  nbImpactMoves( world, world->actors.data + thaw->actorFilter, thaw->ejectSpeed ) )
	{
		nbThawActor( world, thaw->actorFilter );
	}
}

// The overlap of a chunk that could be refined with the damage sphere, estimated on a worker
typedef struct nbOverlapTask
{
	const nbWorld* world;
	const int* candidates;
	const int* items;
	nbPoly** polys;
	const b3Vec3* points;
	float radius;
	float* overlaps;

	// A contact lies on the surface of the piece it hit, a thin board there must not escape the samples
	bool contact;
} nbOverlapTask;

static void nbEstimateOverlap( void* context, int item )
{
	nbOverlapTask* task = context;
	int i = task->items[item];
	const nbChunk* chunk = task->world->chunks.data + task->candidates[i];
	const nbDestructible* destructible = task->world->destructibles.data + chunk->destructibleIndex;
	nbShape_ToPoly( chunk->shape, task->polys[i] );
	nbRandom sampler = nbMakeRandom( destructible->seed, nbHashSeed( task->candidates[i], chunk->generation ) );
	float thinMargin = 0.0f;
	if ( task->contact )
	{
		const nbMaterial* material = destructible->materials + chunk->materialIndex;
		thinMargin = 0.25f * NB_SITE_SPACING * nbGetFragmentSize( task->world, material );
	}
	task->overlaps[i] = nbEstimateSphereOverlap( task->polys[i], task->points[i], task->radius, &sampler, 64, thinMargin );
}

// Replace a chunk by the cells of its fracture job. The children take the place of the chunk in its
// actor, inherit its outer bonds and are glued to each other.
static int nbFinishRefine( nbWorld* world, int chunkIndex, const nbFractureJob* job, nbImpactResult* result )
{
	// Too few sites fit into the chunk, it got no cells
	if ( job->siteCount < 2 )
	{
		return 0;
	}

	int validCount = 0;
	for ( int i = 0; i < job->siteCount; ++i )
	{
		validCount += job->cells[i].shape != NULL ? 1 : 0;
	}

	if ( validCount < 2 )
	{
		for ( int i = 0; i < job->siteCount; ++i )
		{
			nbShape_Destroy( job->cells[i].shape );
		}
		return 0;
	}

	nbChunk* chunk = world->chunks.data + chunkIndex;
	int destructibleIndex = chunk->destructibleIndex;
	int actorIndex = chunk->actorIndex;
	int depth = chunk->depth + 1;
	uint8_t interiorMaterial = chunk->interiorMaterial;
	int materialIndex = chunk->materialIndex;
	nbMaterial material = world->destructibles.data[destructibleIndex].materials[materialIndex];
	bool moments = world->destructibles.data[destructibleIndex].bondMoments;
	const nbShape* parentShape = chunk->shape;
	float parentRadius = parentShape->radius;
	float fragmentSize = nbGetFragmentSize( world, &material );
	b3Vec3 origin = job->origin;

	// Snapshot the interfaces of the parent with its bonded neighbors: the coplanar face pairs.
	// Children can only touch a neighbor through a face they inherited from the parent face of an
	// interface, so the bonds to the neighbors are found without testing every face pair.
	float contactTolerance = 1.0e-4f + 1.0e-5f * parentRadius;
	int interfaceCapacity = 4 * chunk->bondCount + 1;
	nbInterface* interfaces = nbArena_AllocArray( &world->arena, nbInterface, interfaceCapacity );
	int interfaceCount = 0;
	for ( int key = chunk->headBondKey; key != NB_NULL_INDEX; )
	{
		const nbBond* bond = world->bonds.data + ( key >> 1 );
		int side = key & 1;
		int neighborIndex = bond->chunk[side ^ 1];
		key = bond->nextKey[side];

		float fullHealth = nbGetBondStrength( world, bond ) * bond->area;
		float healthFraction = fullHealth > 0.0f ? b3ClampFloat( bond->health / fullHealth, 0.0f, 1.0f ) : 0.0f;
		const nbShape* neighborShape = world->chunks.data[neighborIndex].shape;

		for ( int pf = 0; pf < parentShape->faceCount && interfaceCount < interfaceCapacity; ++pf )
		{
			b3Plane parentPlane = parentShape->planes[pf];
			for ( int nf = 0; nf < neighborShape->faceCount; ++nf )
			{
				b3Plane neighborPlane = neighborShape->planes[nf];
				if ( b3Dot( parentPlane.normal, neighborPlane.normal ) > -0.99985f ||
					 b3AbsFloat( parentPlane.offset + neighborPlane.offset ) > contactTolerance )
				{
					continue;
				}

				if ( interfaceCount < interfaceCapacity )
				{
					interfaces[interfaceCount++] = (nbInterface){ neighborIndex, nf, parentPlane, healthFraction };
				}
			}
		}
	}

	// The rubble that froze on the parent lies within its reach
	uint16_t generation = chunk->generation;
	b3Vec3 center = b3ToVec3( b3TransformWorldPoint( nbActor_GetTransform( world, world->actors.data + actorIndex ),
													 parentShape->centroid ) );
	b3Vec3 reach = { parentRadius, parentRadius, parentRadius };
	b3AABB bounds = { b3Sub( center, reach ), b3Add( center, reach ) };

	// Remove the parent first so the children can take over its place in the actor
	nbDestroyChunk( world, chunkIndex );
	result->fracturedChunkCount += 1;

	int* childIndices = nbArena_AllocArray( &world->arena, int, job->siteCount );
	int* children = nbArena_AllocArray( &world->arena, int, job->siteCount );
	int childCount = 0;
	for ( int i = 0; i < job->siteCount; ++i )
	{
		childIndices[i] = NB_NULL_INDEX;
		const nbCell* cell = job->cells + i;
		if ( cell->shape == NULL )
		{
			continue;
		}

		childIndices[i] =
			nbCreateChunkWithHull( world, destructibleIndex, actorIndex, cell->shape, depth, interiorMaterial, materialIndex );
		if ( childIndices[i] != NB_NULL_INDEX )
		{
			children[childCount++] = childIndices[i];
		}
	}
	result->createdChunkCount += childCount;
	nbPassCarriers( world, chunkIndex, generation, bounds, children, childCount );

	// Glue the children along their shared Voronoi faces
	float minBondArea = 0.01f * fragmentSize * fragmentSize;
	for ( int i = 0; i < job->siteCount; ++i )
	{
		if ( childIndices[i] == NB_NULL_INDEX )
		{
			continue;
		}

		const nbCell* cell = job->cells + i;
		for ( int k = 0; k < cell->neighborCount; ++k )
		{
			const nbCellNeighbor* neighbor = cell->neighbors + k;
			int j = neighbor->site;
			if ( j <= i || childIndices[j] == NB_NULL_INDEX || neighbor->geometry.area < minBondArea )
			{
				continue;
			}

			nbBondGeometry geometry = neighbor->geometry;
			geometry.centroid = b3Add( geometry.centroid, origin );
			nbCreateBond( world, childIndices[i], childIndices[j], &geometry, material.strength * geometry.area );
		}
	}

	// Glue the children to the former neighbors of the parent where their inherited faces touch
	for ( int i = 0; i < job->siteCount; ++i )
	{
		int childIndex = childIndices[i];
		if ( childIndex == NB_NULL_INDEX )
		{
			continue;
		}

		for ( int k = 0; k < interfaceCount; ++k )
		{
			const nbInterface* face = interfaces + k;
			const nbShape* childShape = world->chunks.data[childIndex].shape;
			for ( int cf = 0; cf < childShape->faceCount; ++cf )
			{
				b3Plane childPlane = childShape->planes[cf];
				if ( b3Dot( childPlane.normal, face->parentPlane.normal ) < 0.99999f ||
					 b3AbsFloat( childPlane.offset - face->parentPlane.offset ) > contactTolerance )
				{
					continue;
				}

				// The bond keeps the damage of the parent bond and is as strong as the weaker material
				const nbChunk* neighbor = world->chunks.data + face->neighborIndex;
				nbBondGeometry geometry;
				float area = nbShape_FaceOverlap( childShape, cf, neighbor->shape, face->neighborFace, moments, &geometry );
				float strength = b3MinFloat( material.strength, nbGetChunkMaterial( world, neighbor )->strength );
				float health = strength * area * face->healthFraction;
				if ( area > minBondArea && health > 0.0f )
				{
					nbCreateBond( world, childIndex, face->neighborIndex, &geometry, health );
				}
				break;
			}
		}
	}

	return childCount;
}

static void nbApplyVelocities( nbWorld* world, const nbImpactDef* def, nbRandom* rng, const int* hitActors, int hitActorCount )
{
	b3Vec3 direction = b3Normalize( def->direction );
	bool isDirected = b3LengthSquared( direction ) > 0.5f;
	b3Vec3 normal = b3Normalize( def->normal );
	bool haveNormal = b3LengthSquared( normal ) > 0.5f;
	float reach = 1.5f * def->radius;

	for ( int i = 0; i < world->touchedActors.count; ++i )
	{
		int actorIndex = world->touchedActors.data[i];
		nbActor* actor = world->actors.data + actorIndex;
		if ( actor->isFree || actor->isStatic || actor->isNew == false )
		{
			continue;
		}
		actor->isNew = false;

		// Inherit the velocity field of the source body
		b3Pos center = b3Body_GetWorldCenter( actor->bodyId );
		b3Vec3 offset = b3SubPos( center, actor->sourceCenter );
		b3Vec3 linearVelocity = b3Add( actor->sourceLinearVelocity, b3Cross( actor->sourceAngularVelocity, offset ) );
		b3Vec3 angularVelocity = actor->sourceAngularVelocity;

		if ( def->ejectSpeed > 0.0f )
		{
			b3Vec3 delta = b3SubPos( center, def->point );
			float distance;
			b3Vec3 radial = b3GetLengthAndNormalize( &distance, delta );
			if ( distance < reach )
			{
				float falloff = 1.0f - distance / reach;
				if ( distance < 1.0e-4f )
				{
					radial = isDirected ? direction : b3Vec3_axisY;
				}

				b3Vec3 jitter = nbRandomUnitVector( rng );
				b3Vec3 eject;
				if ( isDirected && haveNormal && -b3Dot( delta, normal ) < 0.4f * def->radius )
				{
					// Crater: fragments near the surface spall back toward the shooter in a cone
					b3Vec3 tangent = b3MulSub( radial, b3Dot( radial, normal ), normal );
					eject = b3Add( b3Add( normal, b3MulSV( 0.8f, tangent ) ), b3MulSV( 0.35f, jitter ) );
				}
				else if ( isDirected )
				{
					// Exit side: the projectile drives the fragments on through the material
					eject = b3Add( b3Add( b3MulSV( 0.8f, direction ), b3MulSV( 0.6f, radial ) ), b3MulSV( 0.35f, jitter ) );
				}
				else
				{
					eject = b3Add( radial, b3MulSV( 0.3f, jitter ) );
				}

				float speed = def->ejectSpeed * falloff * nbRandomRange( rng, 0.6f, 1.0f );
				linearVelocity = b3MulAdd( linearVelocity, speed, b3Normalize( eject ) );
				float spin = falloff * nbRandomRange( rng, 3.0f, 18.0f );
				b3Vec3 spinAxis = nbRandomUnitVector( rng );
				angularVelocity = b3MulAdd( angularVelocity, spin, spinAxis );
			}
		}

		// The fragments of a crushed chunk are pushed out of the wall it sat in, through the free face or the nearer one
		if ( world->pushSpeed > 0.0f )
		{
			float side = world->pushBothSides ? b3Dot( b3SubPos( center, def->point ), world->pushAxis ) : 1.0f;
			linearVelocity = b3MulAdd( linearVelocity, side >= 0.0f ? world->pushSpeed : -world->pushSpeed, world->pushAxis );
		}

		b3Body_SetLinearVelocity( actor->bodyId, linearVelocity );
		b3Body_SetAngularVelocity( actor->bodyId, angularVelocity );
	}

	// Loose debris inside the blast gets pushed as well. Heavy parts barely move.
	if ( def->ejectSpeed <= 0.0f )
	{
		return;
	}

	for ( int i = 0; i < hitActorCount; ++i )
	{
		nbActor* actor = world->actors.data + hitActors[i];
		if ( actor->isFree || actor->isStatic || actor->isRubble || actor->chunkCount == 0 )
		{
			continue;
		}

		b3Pos center = b3Body_GetWorldCenter( actor->bodyId );
		b3Vec3 delta = b3SubPos( center, def->point );
		float distance;
		b3Vec3 radial = b3GetLengthAndNormalize( &distance, delta );
		if ( distance >= reach )
		{
			continue;
		}

		float falloff = 1.0f - distance / reach;
		b3Vec3 push = isDirected ? b3Normalize( b3Add( direction, b3MulSV( 0.5f, radial ) ) ) : radial;
		b3Vec3 velocity = b3Body_GetLinearVelocity( actor->bodyId );
		velocity = b3MulAdd( velocity, falloff * nbGetImpactPush( world, actor, def->ejectSpeed ), push );
		b3Body_SetLinearVelocity( actor->bodyId, velocity );
		b3Body_SetAwake( actor->bodyId, true );
	}
}

nbImpactResult nbApplyImpact( nbWorld* world, const nbImpactDef* def, int actorFilter, bool contact, const nbImpactPush* pushes,
							 int pushCount )
{
	nbImpactResult result = { 0 };
	if ( def->radius <= 0.0f )
	{
		return result;
	}

	uint64_t ticks = b3GetTicks();
	nbBeginOperation( world );
	world->scratchList.count = 0;

	int destructibleFilter = NB_NULL_INDEX;
	if ( NB_IS_NON_NULL( def->destructibleId ) )
	{
		if ( nbGetDestructibleFromId( def->destructibleId, NULL ) == NULL )
		{
			return result;
		}
		destructibleFilter = def->destructibleId.index1 - 1;
	}

	// 1. Query. The rubble in reach that the impact moves comes back to life before the chunks are built, see
	// nbThawImpactRubble. Heavier rubble stays static and only loses the chunks the impact breaks off. A collision
	// damages only the actor that was hit.
	float radius = def->radius;
	b3Pos point = def->point;
	b3AABB box = {
		{ (float)point.x - radius, (float)point.y - radius, (float)point.z - radius },
		{ (float)point.x + radius, (float)point.y + radius, (float)point.z + radius },
	};
	nbImpactThaw thaw = { world, box, def->ejectSpeed, actorFilter, false };

	nbQueryContext queryContext = { world, destructibleFilter, actorFilter };
	b3World_OverlapAABB( world->physicsWorld, box, b3DefaultQueryFilter(), nbQueryCallback, &queryContext );

	int queryCount = world->scratchList.count;
	if ( queryCount == 0 )
	{
		nbThawImpactRubble( &thaw );
		return result;
	}

	// Box3D reports in tree order. Sort for a deterministic result.
	nbSortInts( &world->arena, world->scratchList.data, queryCount );

	int seedDestructible = world->chunks.data[world->scratchList.data[0]].destructibleIndex;
	int* candidates = nbArena_AllocArray( &world->arena, int, queryCount );
	float* overlaps = nbArena_AllocArray( &world->arena, float, queryCount );
	nbImpactFrame* frames = nbArena_AllocArray( &world->arena, nbImpactFrame, queryCount );
	int* hitActors = nbArena_AllocArray( &world->arena, int, queryCount );
	int candidateCount = 0;
	int frameCount = 0;
	int* places = NULL;
	int placeCount = 0;
	if ( queryCount >= NB_MANY_CHUNKS )
	{
		placeCount = world->actors.count;
		places = nbArena_AllocArray( &world->arena, int, placeCount );
		for ( int i = 0; i < placeCount; ++i )
		{
			places[i] = NB_NULL_INDEX;
		}
	}

	for ( int i = 0; i < queryCount; ++i )
	{
		int chunkIndex = world->scratchList.data[i];
		if ( i > 0 && chunkIndex == world->scratchList.data[i - 1] )
		{
			continue;
		}

		nbChunk* chunk = world->chunks.data + chunkIndex;
		const nbImpactFrame* frame = nbFindFrame( frames, frameCount, places, placeCount, chunk->actorIndex );
		if ( frame == NULL )
		{
			nbActor* actor = world->actors.data + chunk->actorIndex;
			b3WorldTransform transform = nbActor_GetTransform( world, actor );
			nbImpactFrame* newFrame = frames + frameCount;
			newFrame->actorIndex = chunk->actorIndex;
			newFrame->localPoint = b3InvTransformWorldPoint( transform, point );
			newFrame->localDirection = b3InvRotateVector( transform.q, def->direction );
			hitActors[frameCount] = chunk->actorIndex;
			if ( places != NULL )
			{
				places[chunk->actorIndex] = frameCount;
			}
			frameCount += 1;
			frame = newFrame;
		}

		float distance = nbShape_Distance( chunk->shape, frame->localPoint );
		if ( distance > radius )
		{
			continue;
		}

		candidates[candidateCount++] = chunkIndex;
	}

	if ( candidateCount == 0 )
	{
		nbThawImpactRubble( &thaw );
		return result;
	}

	world->stats.impactCount += 1;

	// 2. Refine chunks that are much larger than the fragments this impact creates.
	// The fragment count grows with the fracture area, (volume / fragment volume)^(2/3), not with the
	// volume, and the total per impact is capped. This keeps large blasts affordable.
	// The overlaps are estimated on the workers, every chunk with its own random stream, and summed up in candidate order
	nbPoly** polys = nbArena_AllocArray( &world->arena, nbPoly*, candidateCount );
	b3Vec3* points = nbArena_AllocArray( &world->arena, b3Vec3, candidateCount );
	int* overlapItems = nbArena_AllocArray( &world->arena, int, candidateCount );
	int overlapCount = 0;
	for ( int i = 0; i < candidateCount; ++i )
	{
		nbChunk* chunk = world->chunks.data + candidates[i];
		const nbDestructible* destructible = world->destructibles.data + chunk->destructibleIndex;
		const nbMaterial* material = destructible->materials + chunk->materialIndex;
		float fragmentSize = nbGetFragmentSize( world, material );
		float fragmentVolume = fragmentSize * fragmentSize * fragmentSize;

		overlaps[i] = 0.0f;
		polys[i] = NULL;
		bool canRefine = chunk->depth < material->maxDepth && chunk->shape->volume > 3.0f * fragmentVolume &&
						 chunk->shape->radius > 1.2f * fragmentSize;
		if ( canRefine )
		{
			polys[i] = nbArena_AllocArray( &world->arena, nbPoly, 1 );
			points[i] = nbFindFrame( frames, frameCount, places, placeCount, chunk->actorIndex )->localPoint;
			overlapItems[overlapCount++] = i;
		}
	}

	nbOverlapTask overlapTask = { world, candidates, overlapItems, polys, points, radius, overlaps, contact };
	nbParallelFor( world, overlapCount, NB_PARALLEL_OVERLAPS, nbEstimateOverlap, &overlapTask );

	int refineCount = 0;
	float totalOverlap = 0.0f;
	float totalDesired = 0.0f;
	float* desired = nbArena_AllocArray( &world->arena, float, candidateCount );
	for ( int i = 0; i < candidateCount; ++i )
	{
		desired[i] = 0.0f;
		if ( polys[i] == NULL )
		{
			continue;
		}

		const nbChunk* chunk = world->chunks.data + candidates[i];
		const nbDestructible* destructible = world->destructibles.data + chunk->destructibleIndex;
		float fragmentSize = nbGetFragmentSize( world, destructible->materials + chunk->materialIndex );
		float fragmentVolume = fragmentSize * fragmentSize * fragmentSize;
		totalOverlap += overlaps[i];
		refineCount += overlaps[i] > 0.0f ? 1 : 0;

		float ratio = overlaps[i] / fragmentVolume;
		desired[i] = ratio > 0.0f ? 1.5f * nbCbrt( ratio * ratio ) : 0.0f;
		totalDesired += desired[i];
	}

	float fragmentBudget = def->fragmentCount > 0 ? (float)def->fragmentCount : totalDesired;
	fragmentBudget = b3MinFloat( fragmentBudget, (float)world->def.maxFragmentsPerImpact );

	// Set up a job for every chunk in candidate order, then draw the sites and compute the cells on the workers, then
	// build the chunks in candidate order. The result is the same for any number of workers.
	int firstChild = world->touchedChunks.count;
	nbFractureJob* jobs = nbArena_AllocArray( &world->arena, nbFractureJob, candidateCount );
	nbRefinePrep* preps = nbArena_AllocArray( &world->arena, nbRefinePrep, candidateCount );
	int* jobCandidates = nbArena_AllocArray( &world->arena, int, candidateCount );
	int jobCount = 0;
	for ( int i = 0; i < candidateCount && refineCount > 0; ++i )
	{
		if ( overlaps[i] <= 0.0f )
		{
			continue;
		}

		// Share the budget by damaged volume
		float share = def->fragmentCount > 0 ? overlaps[i] / totalOverlap : desired[i] / b3MaxFloat( totalDesired, 1.0e-6f );
		int innerCount = (int)( fragmentBudget * share + 0.5f );
		innerCount = innerCount < 3 ? 3 : ( innerCount > 192 ? 192 : innerCount );

		nbPrepareRefine( world, candidates[i], polys[i], points[i], radius, innerCount, jobs + jobCount, preps + jobCount );
		jobCandidates[jobCount] = i;
		jobCount += 1;
	}

	if ( jobCount > 0 )
	{
		uint64_t fractureTicks = b3GetTicks();
		nbRefineTask refineTask = { jobs, preps };
		nbRunFractureJobs( world, jobs, jobCount, nbDrawRefineSites, &refineTask, nbThawImpactRubble, &thaw );
		result.fractureTime = b3GetMilliseconds( fractureTicks );

		for ( int k = 0; k < jobCount; ++k )
		{
			int i = jobCandidates[k];
			if ( nbFinishRefine( world, candidates[i], jobs + k, &result ) > 0 )
			{
				candidates[i] = NB_NULL_INDEX;
			}
		}
	}

	nbThawImpactRubble( &thaw );

	// 3. Damage bonds around the impact. Every bond is visited once.
	world->bondStamp += 1;
	uint32_t stamp = world->bondStamp;
	int touchedEnd = world->touchedChunks.count;
	int damageCount = candidateCount + ( touchedEnd - firstChild );
	int* damageChunks = nbArena_AllocArray( &world->arena, int, damageCount );
	int damageChunkCount = 0;
	for ( int i = 0; i < candidateCount; ++i )
	{
		if ( candidates[i] != NB_NULL_INDEX )
		{
			damageChunks[damageChunkCount++] = candidates[i];
		}
	}
	for ( int i = firstChild; i < touchedEnd; ++i )
	{
		int chunkIndex = world->touchedChunks.data[i];
		if ( world->chunks.data[chunkIndex].shape != NULL )
		{
			damageChunks[damageChunkCount++] = chunkIndex;
		}
	}

	for ( int i = 0; i < damageChunkCount; ++i )
	{
		int chunkIndex = damageChunks[i];
		nbChunk* chunk = world->chunks.data + chunkIndex;
		if ( chunk->shape == NULL )
		{
			continue;
		}

		const nbImpactFrame* frame = nbFindFrame( frames, frameCount, places, placeCount, chunk->actorIndex );
		if ( frame == NULL )
		{
			continue;
		}

		for ( int key = chunk->headBondKey; key != NB_NULL_INDEX; )
		{
			int bondIndex = key >> 1;
			nbBond* bond = world->bonds.data + bondIndex;
			int side = key & 1;
			key = bond->nextKey[side];

			if ( bond->stamp == stamp )
			{
				continue;
			}
			bond->stamp = stamp;

			float distance = b3Distance( bond->centroid, frame->localPoint );
			if ( distance >= radius )
			{
				continue;
			}

			bond->health -= def->damage * ( 1.0f - distance / radius );
			if ( def->damage > 0.0f )
			{
				world->destructibles.data[chunk->destructibleIndex].damaged = true;
			}

			if ( bond->health <= 0.0f )
			{
				nbDestroyBond( world, bondIndex );
				result.brokenBondCount += 1;
			}
		}
	}

	// 4. A body that hit with contacts pushes the static chunk under each of them with the damage of that contact. The
	// chunk passes the push on to its bonds, and a chunk whose bonds together cannot take it breaks out, like a piece of a
	// board that hangs on by one bond after the hit before. A chunk glued to the world holds.
	for ( int k = 0; k < pushCount; ++k )
	{
		int pushed = NB_NULL_INDEX;
		float nearest = NB_PUSH_REACH;
		for ( int i = 0; i < damageChunkCount; ++i )
		{
			const nbChunk* chunk = world->chunks.data + damageChunks[i];
			if ( chunk->shape == NULL || world->actors.data[chunk->actorIndex].isStatic == false )
			{
				continue;
			}

			b3WorldTransform transform = nbActor_GetTransform( world, world->actors.data + chunk->actorIndex );
			float distance = nbShape_Distance( chunk->shape, b3InvTransformWorldPoint( transform, pushes[k].point ) );
			if ( distance < nearest )
			{
				nearest = distance;
				pushed = damageChunks[i];
			}
		}

		if ( pushed == NB_NULL_INDEX )
		{
			continue;
		}

		nbChunk* chunk = world->chunks.data + pushed;
		if ( ( chunk->flags & nb_chunkAnchored ) != 0 || chunk->bondCount == 0 )
		{
			continue;
		}

		float health = 0.0f;
		for ( int key = chunk->headBondKey; key != NB_NULL_INDEX; )
		{
			const nbBond* bond = world->bonds.data + ( key >> 1 );
			health += b3MaxFloat( bond->health, 0.0f );
			key = bond->nextKey[key & 1];
		}
		if ( pushes[k].damage <= health )
		{
			continue;
		}

		while ( chunk->headBondKey != NB_NULL_INDEX )
		{
			nbDestroyBond( world, chunk->headBondKey >> 1 );
			result.brokenBondCount += 1;
		}
	}

	// 5. Islands
	nbSplitActors( world, &result );

	// 6. Physics
	nbCommitPhysics( world );

	nbRandom rng = nbMakeRandom( world->destructibles.data[seedDestructible].seed, nbHashSeed( world->stats.impactCount, 0xe7ec7 ) );
	nbApplyVelocities( world, def, &rng, hitActors, frameCount );

	// Rubble the impact broke pieces off may have lost what carried it. It comes back to life and freezes again right
	// away if it is still carried, see nbIsQuiet. Otherwise a house would hang in the air once the grenades took away
	// the walls it stood on.
	for ( int i = 0; i < world->touchedActors.count; ++i )
	{
		int actorIndex = world->touchedActors.data[i];
		nbActor* actor = world->actors.data + actorIndex;
		if ( actor->isFree == false && actor->isRubble && actor->lostPieces )
		{
			nbThawActor( world, actorIndex );
		}
		world->actors.data[actorIndex].lostPieces = false;
	}
	world->touchedActors.count = 0;

	result.totalTime = b3GetMilliseconds( ticks );
	world->stats.lastImpactTime = result.totalTime;
	world->stats.lastFractureTime = result.fractureTime;
	world->stats.fractureCount += result.fracturedChunkCount;
	return result;
}

nbImpactResult nbWorld_ApplyImpact( nbWorldId worldId, const nbImpactDef* def )
{
	nbWorld* world = nbGetWorldFromId( worldId );
	if ( world == NULL )
	{
		return (nbImpactResult){ 0 };
	}

	NB_ZONE( impact_zone, "Impact" );
	uint64_t ticks = b3GetTicks();
	nbImpactResult result = nbApplyImpact( world, def, NB_NULL_INDEX, false, NULL, 0 );

	// After the fracture, so it pushes the fresh fragments as well. Standing figures that it hits hard enough fall first,
	// so it throws their bones too.
	if ( def->explosionImpulse > 0.0f )
	{
		nbBlastFigures( world, def );
		b3ExplosionDef explosion = b3DefaultExplosionDef();
		explosion.position = def->point;
		explosion.radius = def->radius;
		explosion.falloff = def->radius;
		explosion.impulsePerArea = def->explosionImpulse;
		b3World_Explode( world->physicsWorld, &explosion );

		// The ragdolls begin the next step as the blast threw them
		if ( world->figures.count > 0 )
		{
			nbReadFigureVelocities( world );
		}
	}

	NB_ZONE_END( impact_zone );
	world->profile.stages[nb_profileImpacts] += b3GetMilliseconds( ticks );
	world->profile.impactCount += 1;
	return result;
}

bool nbWorld_CastImpact( nbWorldId worldId, b3Pos origin, b3Vec3 translation, const nbImpactDef* def, nbImpactResult* result )
{
	nbWorld* world = nbGetWorldFromId( worldId );
	if ( world == NULL )
	{
		return false;
	}

	b3RayResult ray = b3World_CastRayClosest( world->physicsWorld, origin, translation, b3DefaultQueryFilter() );
	if ( ray.hit == false )
	{
		return false;
	}

	int chunkIndex = nbFindChunkFromShape( world, ray.shapeId );
	if ( chunkIndex == NB_NULL_INDEX )
	{
		return false;
	}

	if ( NB_IS_NON_NULL( def->destructibleId ) && world->chunks.data[chunkIndex].destructibleIndex != def->destructibleId.index1 - 1 )
	{
		return false;
	}

	nbImpactDef impact = *def;
	impact.point = ray.point;
	impact.direction = b3Normalize( translation );
	impact.normal = ray.normal;

	nbImpactResult impactResult = nbWorld_ApplyImpact( worldId, &impact );
	if ( result != NULL )
	{
		*result = impactResult;
	}
	return true;
}
