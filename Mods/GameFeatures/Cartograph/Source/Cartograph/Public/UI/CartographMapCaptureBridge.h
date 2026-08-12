#pragma once

#include "CoreMinimal.h"
#include "Math/Box2D.h"

#include "Util/CartographBuildingMarkerPointCache.h"

#include "CartographMapCaptureBridge.generated.h"


class AActor;
class UCartographBuildingMarkerComponent;
class UMaterialInterface;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UWorld;


/// Owns the offscreen rendering stack for the map:
///
///   [UCartographBuildingMarkerComponent]  -- instanced marker quads (the grid)
///          ^ aimed straight down (orthographic)
///   [USceneCaptureComponent2D]  -- renders the ISM into
///   [UTextureRenderTarget2D]    -- single persistent target shown by the UI widget
///
/// Everything lives inside an invisible orphan UWorld (EWorldType::Inactive) so
/// the capture never touches gameplay rendering. Call Capture() after point
/// cache changes; call Shutdown() when the map closes to fully release resources.
UCLASS()
class CARTOGRAPH_API UCartographMapCaptureBridge : public UObject
{
	GENERATED_BODY()

public:
	/// Creates the orphan world, persistent render target, scene capture, and ISM component.
	/// InRenderTextureSize is in pixels for both axes (the target is square).
	/// If InRenderTarget is null a new transient target is created (owned by this bridge).
	/// InMarkerMaterial, when set, is applied to the marker component; otherwise the
	/// component falls back to a default material.
	bool Initialize(const FBox2D& InMapBounds, const TSharedPtr<FCartographBuildingMarkerPointCache>& InPointCache, int32 InRenderTextureSize, UTextureRenderTarget2D* InRenderTarget = nullptr, UMaterialInterface* InMarkerMaterial = nullptr);

	/// Renders the current point cache state into the render target.
	void Capture();

	bool IsValid() const { return SceneCapture != nullptr && RenderTarget != nullptr; }

	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }
	UCartographBuildingMarkerComponent* GetMarkerComponent() const { return MarkerComponent; }
	const TSharedPtr<FCartographBuildingMarkerPointCache>& GetPointCache() const { return PointCache; }

	/// Pass-throughs to the ISM marker component.
	void SyncAllFromCache();
	void SyncCells(TArrayView<const FIntPoint> Cells);
	void SyncPoints(TArrayView<const int32> PointIndices);
	bool AddPointInstance(int32 PointIndex);
	bool RemovePointInstance(int32 PointIndex);
	bool UpdatePointInstance(int32 PointIndex);

	/// Tears everything down: clears the target, releases resources, destroys the
	/// orphan world, flushes the render thread, and collects garbage.
	void Shutdown();

private:
	bool CreateOrphanWorld();
	void CreateRenderTarget(int32 Width, int32 Height, UTextureRenderTarget2D* InRenderTarget);

	/// True when this bridge created the render target itself and is responsible for releasing it.
	bool bOwnsRenderTarget = false;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	UPROPERTY(Transient)
	TObjectPtr<AActor> CaptureActor;

	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> SceneCapture;

	UPROPERTY(Transient)
	TObjectPtr<UCartographBuildingMarkerComponent> MarkerComponent;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> MarkerMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UWorld> OrphanWorld;

	TSharedPtr<FCartographBuildingMarkerPointCache> PointCache;
	FBox2D MapBounds{ ForceInit };
};
