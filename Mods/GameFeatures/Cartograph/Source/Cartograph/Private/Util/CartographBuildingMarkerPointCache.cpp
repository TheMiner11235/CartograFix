#include "Util/CartographBuildingMarkerPointCache.h"

#include "CartographGameInstanceModule.h"


FCartographBuildingMarkerPointCache FCartographBuildingMarkerPointCache::CreateDefault()
{
	return FCartographBuildingMarkerPointCache{
		FBox2D{ { WEST_BOUND_CENTIMETERS, NORTH_BOUND_CENTIMETERS }, { EAST_BOUND_CENTIMETERS, SOUTH_BOUND_CENTIMETERS } },
		DefaultCellSizeCm
	};
}


void FCartographBuildingMarkerPointCache::Initialize(const FBox2D& InBounds, double InCellSize)
{
	Clear();

	if (InCellSize <= 0.0)
	{
		CARTO_LOG_ERROR("Point cache cell size must be positive");
		return;
	}

	Bounds = InBounds;
	CellSize = InCellSize;

	GridSizeX = FMath::Max(1, FMath::CeilToInt((Bounds.Max.X - Bounds.Min.X) / CellSize));
	GridSizeY = FMath::Max(1, FMath::CeilToInt((Bounds.Max.Y - Bounds.Min.Y) / CellSize));

	Cells.SetNum(GridSizeX * GridSizeY);

	CARTO_LOG_DEBUG("Point Cache Initialized. Grid: %d x %d, CellSize: %.1f", GridSizeX, GridSizeY, CellSize);
}


int32 FCartographBuildingMarkerPointCache::AddPoint(const FCartographPointData& Point)
{
	if (Cells.IsEmpty())
	{
		CARTO_LOG_ERROR("Point cache is not initialized");
		return INDEX_NONE;
	}

	const int32 CellIndex = CellToIndex(WorldToCell(Point.Location));

	int32 PointIndex = INDEX_NONE;
	if (!FreeIndices.IsEmpty())
	{
		PointIndex = FreeIndices.Pop(EAllowShrinking::No);
		Points[PointIndex] = Point;
		PointCells[PointIndex] = CellIndex;
	}
	else
	{
		PointIndex = Points.Num();
		Points.Add(Point);
		PointCells.Add(CellIndex);
	}

	Cells[CellIndex].Add(PointIndex);
	PointCount++;

	return PointIndex;
}


bool FCartographBuildingMarkerPointCache::RemovePoint(int32 PointIndex)
{
	if (!IsPointValid(PointIndex))
	{
		return false;
	}

	const int32 CellIndex = PointCells[PointIndex];
	Cells[CellIndex].Remove(PointIndex);

	PointCells[PointIndex] = INDEX_NONE;
	Points[PointIndex] = FCartographPointData{};
	FreeIndices.Add(PointIndex);

	PointCount--;
	return true;
}


void FCartographBuildingMarkerPointCache::Clear()
{
	Points.Empty();
	PointCells.Empty();
	FreeIndices.Empty();
	Cells.Empty();

	GridSizeX = 0;
	GridSizeY = 0;
	PointCount = 0;
}


FCartographPointData& FCartographBuildingMarkerPointCache::GetPoint(int32 PointIndex)
{
	check(Points.IsValidIndex(PointIndex));
	return Points[PointIndex];
}


const FCartographPointData& FCartographBuildingMarkerPointCache::GetPoint(int32 PointIndex) const
{
	check(Points.IsValidIndex(PointIndex));
	return Points[PointIndex];
}


bool FCartographBuildingMarkerPointCache::IsPointValid(int32 PointIndex) const
{
	return Points.IsValidIndex(PointIndex) && PointCells[PointIndex] != INDEX_NONE;
}


FIntPoint FCartographBuildingMarkerPointCache::WorldToCell(const FVector2D& Location) const
{
	int32 X = 0;
	int32 Y = 0;
	if (CellSize > 0.0 && GridSizeX > 0 && GridSizeY > 0)
	{
		X = FMath::FloorToInt((Location.X - Bounds.Min.X) / CellSize);
		Y = FMath::FloorToInt((Location.Y - Bounds.Min.Y) / CellSize);
	}
	return {
		FMath::Clamp(X, 0, GridSizeX - 1),
		FMath::Clamp(Y, 0, GridSizeY - 1)
	};
}


int32 FCartographBuildingMarkerPointCache::CellToIndex(const FIntPoint& Cell) const
{
	return Cell.Y * GridSizeX + Cell.X;
}


const TArray<int32>& FCartographBuildingMarkerPointCache::GetCellPoints(const FIntPoint& Cell) const
{
	return Cells[CellToIndex(Cell)];
}


FIntPoint FCartographBuildingMarkerPointCache::GetCellForPoint(int32 PointIndex) const
{
	if (!IsPointValid(PointIndex))
	{
		return { INDEX_NONE, INDEX_NONE };
	}
	const int32 CellIndex = PointCells[PointIndex];
	return { CellIndex % GridSizeX, CellIndex / GridSizeX };
}


TArray<FIntPoint> FCartographBuildingMarkerPointCache::GetCellsInBox(const FBox2D& Box) const
{
	TArray<FIntPoint> Result;
	if (GridSizeX <= 0 || GridSizeY <= 0 || !Box.bIsValid)
	{
		return Result;
	}

	const FIntPoint MinCell = WorldToCell(Box.Min);
	const FIntPoint MaxCell = WorldToCell(Box.Max);

	for (int32 Y = MinCell.Y; Y <= MaxCell.Y; ++Y)
	{
		for (int32 X = MinCell.X; X <= MaxCell.X; ++X)
		{
			Result.Add({ X, Y });
		}
	}

	return Result;
}


FTransform FCartographBuildingMarkerPointCache::MakeInstanceTransform(const FCartographPointData& Point, float UnitQuadSizeCm)
{
	const FVector Scale{ Point.Size.X * UnitQuadSizeCm, Point.Size.Y * UnitQuadSizeCm, 1.0f };
	return FTransform{
		FRotator{ 0.0f, Point.Rotation, 0.0f },
		FVector{ Point.Location, 0.0f },
		Scale
	};
}


void FCartographBuildingMarkerPointCache::GetCustomPrimitiveData(const FCartographPointData& Point, FVector4 OutData[4])
{
	OutData[0] = { Point.Color.R, Point.Color.G, Point.Color.B, Point.Color.A };
	OutData[1] = { Point.OutlineColor.R, Point.OutlineColor.G, Point.OutlineColor.B, Point.OutlineColor.A };
	OutData[2] = {
		static_cast<float>(static_cast<uint32>(Point.PointType)),
		Point.OutlineThickness,
		static_cast<float>(Point.IconAtlasIndex),
		0.0f
	};
	OutData[3] = FVector4::ZeroVector;
}
