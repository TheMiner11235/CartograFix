#pragma once

#include "CoreMinimal.h"
#include "Math/Box2D.h"

#include "CartographDataStructure.h"


/// Per-building render point, cached once per building instance so the renderer
/// (ISM grid / Niagara) only has to read data instead of rebuilding canvas items.
struct FCartographPointData
{
	/// World XY position (cm), Z is ignored since the map is top-down.
	FVector2D Location = FVector2D::ZeroVector;

	/// Rotation around the Z axis in degrees.
	float Rotation = 0.0f;

	/// Footprint size in cm. This becomes the scale of the ISM quad.
	FVector2D Size = FVector2D::ZeroVector;

	/// Main tint of the marker.
	FLinearColor Color = FLinearColor::White;

	/// Outline tint of the marker.
	FLinearColor OutlineColor = FLinearColor::Black;

	/// Outline thickness in pixels/texels.
	float OutlineThickness = 0.0f;

	/// Hash of the buildable class, used for layer filtering and identification.
	uint32 ClassHash = 0;

	/// What the point represents (Icon/Rectangle/Spline/...).
	EBuildingDataType PointType = EBuildingDataType::Invalid;

	/// Index into the icon texture atlas. 0 = no icon, colored quad instead.
	uint32 IconAtlasIndex = 0;

	/// Index of this point inside its cell's ISM instance buffer, INDEX_NONE until the grid is populated.
	int32 InstanceId = INDEX_NONE;

	/// World-space AABB, used for culling and for computing scissor/redraw areas.
	FBox2D VisualBox{ ForceInit };
};


/// Grid-based cache of building markers.
///
/// The map is split into fixed-size cells. Each cell owns a list of point indices.
/// Points are stored in a stable array with a free-list, so indices stay valid
/// across insert/remove (useful for keeping ISM instances in sync).
class FCartographBuildingMarkerPointCache
{
public:
	FCartographBuildingMarkerPointCache() = default;

	FCartographBuildingMarkerPointCache(const FBox2D& InBounds, double InCellSize)
	{
		Initialize(InBounds, InCellSize);
	}

	/// Creates a cache over the full map bounds at the default cell size.
	static FCartographBuildingMarkerPointCache CreateDefault();

	void Initialize(const FBox2D& InBounds, double InCellSize);

	/// Adds a point, returning its stable index (INDEX_NONE if the cache isn't initialized).
	int32 AddPoint(const FCartographPointData& Point);

	/// Removes a point. Returns false if the index was already dead or invalid.
	bool RemovePoint(int32 PointIndex);

	/// Removes every point and resets the grid.
	void Clear();

	FCartographPointData& GetPoint(int32 PointIndex);
	const FCartographPointData& GetPoint(int32 PointIndex) const;
	bool IsPointValid(int32 PointIndex) const;
	int32 NumPoints() const { return PointCount; }
	/// Number of slots in the stable point array (includes dead, reusable slots).
	int32 GetPointCapacity() const { return Points.Num(); }

	/// Cell that contains the given world location.
	FIntPoint WorldToCell(const FVector2D& Location) const;

	/// Flattened cell index for a grid coordinate.
	int32 CellToIndex(const FIntPoint& Cell) const;

	/// Point indices currently living in a cell. Index is flattened via CellToIndex.
	const TArray<int32>& GetCellPoints(const FIntPoint& Cell) const;

	/// Cell that a point lives in, or {INDEX_NONE, INDEX_NONE} if dead/invalid.
	FIntPoint GetCellForPoint(int32 PointIndex) const;

	/// All cells overlapping the given world-space box.
	TArray<FIntPoint> GetCellsInBox(const FBox2D& Box) const;

	const FBox2D& GetBounds() const { return Bounds; }
	double GetCellSize() const { return CellSize; }
	FIntPoint GetGridDimensions() const { return { GridSizeX, GridSizeY }; }
	int32 GetCellCount() const { return Cells.Num(); }

	/// Instance transform for an ISM quad centered at the point's location.
	/// UnitQuadSizeCm scales the point's Size into final quad dimensions.
	static FTransform MakeInstanceTransform(const FCartographPointData& Point, float UnitQuadSizeCm = 1.0f);

	/// Fills the 4 custom primitive data vectors the marker material reads per instance.
	static void GetCustomPrimitiveData(const FCartographPointData& Point, FVector4 OutData[4]);

	static constexpr double DefaultCellSizeCm = 10000.0;

private:
	FBox2D Bounds;
	double CellSize = 0.0;
	int32 GridSizeX = 0;
	int32 GridSizeY = 0;

	/// Stable point storage. Slots of dead points are reused via FreeIndices.
	TArray<FCartographPointData> Points;
	/// Parallel to Points: flattened cell index, INDEX_NONE when the slot is free.
	TArray<int32> PointCells;
	/// Reusable dead slot indices.
	TArray<int32> FreeIndices;
	/// Per-cell lists of live point indices, indexed by CellToIndex.
	TArray<TArray<int32>> Cells;

	int32 PointCount = 0;
};
