#pragma once
#include "CoreMinimal.h"
#include "GinzaUnits.h"
#include "MeshDescription.h"
#include "Sim/Course.h"
#include "StaticMeshAttributes.h"

/** What the ground of the driving school's course is made of: kerb stones, the marks of years on the asphalt, grass. */
namespace Ground
{
using sim::Outline;
using sim::Point;

/** Outline moved inwards by D (counter-clockwise outlines). */
sim::Outline Inset(const sim::Outline& P, double D);

/** Polygons in the slice frame (counter-clockwise seen from outside), one mesh section per material. */
struct FBuilder
{
	FMeshDescription D;
	FStaticMeshAttributes Attr;
	TMap<FName, FPolygonGroupID> Groups;
	FBuilder() : Attr(D) { Attr.Register(); }

	void Face(const TCHAR* Material, const TArray<FVector>& P, bool bWall)
	{
		FPolygonGroupID* G = Groups.Find(Material);
		if (!G)
		{
			G = &Groups.Add(Material, D.CreatePolygonGroup());
			Attr.GetPolygonGroupMaterialSlotNames()[*G] = Material;
		}
		FVector Up = FVector::ZeroVector;                                    // Newell: also right for outlines with dents
		for (int32 I = 0, J = P.Num() - 1; I < P.Num(); J = I++) Up += FVector((P[J].Y - P[I].Y) * (P[J].Z + P[I].Z), (P[J].Z - P[I].Z) * (P[J].X + P[I].X), (P[J].X - P[I].X) * (P[J].Y + P[I].Y));
		Up.Normalize();
		const FVector Along = bWall ? (P[1] - P[0]).GetSafeNormal() : FVector(1, 0, 0);
		TArray<FVertexInstanceID> Loop;
		for (const FVector& Q : P)
		{
			const FVertexID V = D.CreateVertex();
			Attr.GetVertexPositions()[V] = FVector3f(Ginza::Pos(Q.X, Q.Y, Q.Z));
			const FVertexInstanceID W = D.CreateVertexInstance(V);
			Attr.GetVertexInstanceNormals()[W] = FVector3f(Up.X, -Up.Y, Up.Z);
			Attr.GetVertexInstanceTangents()[W] = FVector3f(Along.X, -Along.Y, Along.Z);
			Attr.GetVertexInstanceBinormalSigns()[W] = 1.f;
			Attr.GetVertexInstanceColors()[W] = FVector4f(1, 1, 1, 1);
			Attr.GetVertexInstanceUVs().Set(W, 0, bWall ? FVector2f(FVector::DotProduct(Q, Along), -Q.Z) : FVector2f(Q.X, -Q.Y));
			Loop.Add(W);
		}
		D.CreatePolygon(*G, Loop);
	}
	/** A piece of a stain (materials of the kind "stain"): four corners, and for each how strong it is there (0 to 1) and where across its width (0 and 1: the edges, 0.5: the middle). */
	void Stain(const TCHAR* Material, const FVector (&P)[4], const FVector2f (&Uv)[4]);
	/** Level ground of any shape: the first ring counter-clockwise, holes clockwise. The mesh's own way to cut a polygon up gets lost in long outlines with dents. */
	void Cover(const TCHAR* Material, const TArray<TArray<FVector>>& Rings);
	void Flat(const TCHAR* Material, const Outline& P, double Z) { TArray<FVector> Q; for (const Point& V : P) Q.Add(FVector(V.first, V.second, Z)); Face(Material, Q, false); }
	void Strip(const TCHAR* Material, double X0, double Y0, double X1, double Y1, double Width, double Z)
	{
		const double L = FMath::Max(std::hypot(X1 - X0, Y1 - Y0), 1e-6), Nx = -(Y1 - Y0) / L * Width / 2, Ny = (X1 - X0) / L * Width / 2;
		Flat(Material, {{X0 - Nx, Y0 - Ny}, {X1 - Nx, Y1 - Ny}, {X1 + Nx, Y1 + Ny}, {X0 + Nx, Y0 + Ny}}, Z);
	}
};

/** Kerb stones along an outline: a rounded edge, 15 cm of top, and a joint every 60 cm. Foot: the height of the road at a corner of the outline. */
void Kerb(FBuilder& Stone, FBuilder& Stains, const sim::Island& I, TFunctionRef<double(size_t)> Foot);
/** Cracks filled with tar, the trails of the tyres, oil where cars wait, dirt along the kerbs. */
void Wear(FBuilder& Stains, const sim::Course& Map);
/** Where tufts of grass stand: on the islands and in a strip around the course; Free says where none can be. */
void Grass(const sim::Course& Map, TArray<FTransform>& Tufts, TArray<FTransform>& Weeds);
}
