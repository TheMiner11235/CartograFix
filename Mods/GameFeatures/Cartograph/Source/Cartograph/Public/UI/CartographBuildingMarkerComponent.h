#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"

#include "Util/CartographBuildingMarkerPointCache.h"

#include "CartographBuildingMarkerComponent.generated.h"


class UMaterialInterface;
class UStaticMesh;


/// ISM-based grid renderer for building markers.
///
/// One component renders the whole map: each cached point maps 1:1 to an ISM
/// instance (instance index == point index), so everything draws in a single
/// instanced pass. The point cache's cell grid is used to scope incremental
/// updates, so a changed cell only touches that cell's points.
///
/// Removed points are hidden (zero-scale instance) instead of removed, keeping
/// the instance <-> point index mapping stable forever.
///
/// Per-instance look & feel is pushed through Custom Primitive Data:
///   Data[0] = { Color }                                 (floats 0-3)
///   Data[1] = { OutlineColor }                          (floats 4-7)
///   Data[2] = { PointType, OutlineThickness, IconAtlasIndex, 0 } (floats 8-11)
///   Data[3] = reserved                                  (floats 12-15)
UCLASS(ClassGroup = "Cartograph", meta = (BlueprintSpawnableComponent))
class CARTOGRAPH_API UCartographBuildingMarkerComponent : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	UCartographBuildingMarkerComponent();

	/// Binds the shared point cache and the map bounds this component covers.
	void Initialize(const TSharedPtr<FCartographBuildingMarkerPointCache>& InPointCache, const FBox2D& InMapBounds);

	/// Full rebuild of every instance from the cache (initial load / full redraw).
	void SyncAllFromCache();

	/// Rebuilds the instances for one cell's points.
	void SyncCell(const FIntPoint& Cell);

	/// Rebuilds the instances for the given cells' points.
	void SyncCells(TArrayView<const FIntPoint> Cells);

	/// Rebuilds the instances for the given points.
	void SyncPoints(TArrayView<const int32> PointIndices);

	/// Adds/refreshes the instance for a single point. False if invalid or not initialized.
	bool AddPointInstance(int32 PointIndex);

	/// Hides the instance for a single point. The slot is kept so the index stays valid.
	bool RemovePointInstance(int32 PointIndex);

	/// Refreshes a single point's instance (hides it if the point is dead).
	bool UpdatePointInstance(int32 PointIndex);

	/// Float index into the per-instance custom data where the given Vector4 starts.
	static int32 GetCustomDataFloatIndex(int32 VectorIndex) { return VectorIndex * 4; }

	/// Number of per-instance Vector4s pushed for every point.
	static constexpr int32 CustomDataVectorCount = 4;

	/// Scale factor converting a point's Size (cm) into the instanced quad's world scale.
	/// Use 1 / (mesh size in cm). Defaults to 1/100 for the engine's Plane mesh.
	UPROPERTY(EditDefaultsOnly, Category = "Marker")
	float UnitQuadSizeCm = 0.01f;

	/// Mesh instanced per marker point. Defaults to the engine's Plane.
	UPROPERTY(EditDefaultsOnly, Category = "Marker")
	TObjectPtr<UStaticMesh> MarkerMesh;

	/// Material used for the marker quads. Must read PerInstanceCustomData0..3.
	UPROPERTY(EditDefaultsOnly, Category = "Marker")
	TObjectPtr<UMaterialInterface> MarkerMaterial;

protected:
	virtual void OnRegister() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	void EnsureInstanceCapacity(int32 RequiredCapacity);
	void PushCustomPrimitiveDataForPoint(int32 InstanceIndex, const FCartographPointData& Point);

	TSharedPtr<FCartographBuildingMarkerPointCache> PointCache;
	FBox2D MapBounds{ ForceInit };
	bool bInitialized = false;
};
