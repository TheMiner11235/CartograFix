#include "UI/CartographBuildingMarkerComponent.h"

#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"


UCartographBuildingMarkerComponent::UCartographBuildingMarkerComponent()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
	SetMobility(EComponentMobility::Movable);
}


void UCartographBuildingMarkerComponent::Initialize(const TSharedPtr<FCartographBuildingMarkerPointCache>& InPointCache, const FBox2D& InMapBounds)
{
	PointCache = InPointCache;
	MapBounds = InMapBounds;
	bInitialized = PointCache.IsValid();

	if (bInitialized)
	{
		ClearInstances();
	}
}


void UCartographBuildingMarkerComponent::SyncAllFromCache()
{
	if (!bInitialized || !PointCache)
	{
		return;
	}

	ClearInstances();

	const int32 Capacity = PointCache->GetPointCapacity();
	EnsureInstanceCapacity(Capacity);

	const FTransform DeadTransform{ FVector::ZeroVector, FRotator::ZeroRotator, FVector::ZeroVector };

	for (int32 PointIndex = 0; PointIndex < Capacity; ++PointIndex)
	{
		if (PointCache->IsPointValid(PointIndex))
		{
			const FCartographPointData& Point = PointCache->GetPoint(PointIndex);
			UpdateInstanceTransform(PointIndex, FCartographBuildingMarkerPointCache::MakeInstanceTransform(Point, UnitQuadSizeCm), false, false, true);
			PushCustomPrimitiveDataForPoint(PointIndex, Point);
		}
		else
		{
			UpdateInstanceTransform(PointIndex, DeadTransform, false, false, true);
		}
	}

	UpdateBounds();
	MarkRenderStateDirty();
}


void UCartographBuildingMarkerComponent::SyncCell(const FIntPoint& Cell)
{
	if (!bInitialized || !PointCache)
	{
		return;
	}

	const TArray<int32>& CellPoints = PointCache->GetCellPoints(Cell);
	SyncPoints(CellPoints);
}


void UCartographBuildingMarkerComponent::SyncCells(TArrayView<const FIntPoint> Cells)
{
	if (!bInitialized || !PointCache)
	{
		return;
	}

	for (const FIntPoint& Cell : Cells)
	{
		for (int32 PointIndex : PointCache->GetCellPoints(Cell))
		{
			UpdatePointInstance(PointIndex);
		}
	}

	UpdateBounds();
}


void UCartographBuildingMarkerComponent::SyncPoints(TArrayView<const int32> PointIndices)
{
	if (!bInitialized || !PointCache)
	{
		return;
	}

	for (int32 PointIndex : PointIndices)
	{
		UpdatePointInstance(PointIndex);
	}

	UpdateBounds();
}


bool UCartographBuildingMarkerComponent::AddPointInstance(int32 PointIndex)
{
	if (!bInitialized || !PointCache || !PointCache->IsPointValid(PointIndex))
	{
		return false;
	}

	EnsureInstanceCapacity(PointIndex + 1);

	const FCartographPointData& Point = PointCache->GetPoint(PointIndex);
	UpdateInstanceTransform(PointIndex, FCartographBuildingMarkerPointCache::MakeInstanceTransform(Point, UnitQuadSizeCm), false, true, true);
	PushCustomPrimitiveDataForPoint(PointIndex, Point);

	UpdateBounds();
	return true;
}


bool UCartographBuildingMarkerComponent::RemovePointInstance(int32 PointIndex)
{
	if (!bInitialized || GetInstanceCount() <= PointIndex)
	{
		return false;
	}

	const FTransform DeadTransform{ FVector::ZeroVector, FRotator::ZeroRotator, FVector::ZeroVector };
	UpdateInstanceTransform(PointIndex, DeadTransform, false, true, true);

	const FVector4 ZeroData[CustomDataVectorCount]{ FVector4::ZeroVector, FVector4::ZeroVector, FVector4::ZeroVector, FVector4::ZeroVector };
	for (int32 k = 0; k < CustomDataVectorCount; ++k)
	{
		SetCustomPrimitiveDataVector4(GetCustomDataFloatIndex(k), ZeroData[k], PointIndex);
	}

	UpdateBounds();
	return true;
}


bool UCartographBuildingMarkerComponent::UpdatePointInstance(int32 PointIndex)
{
	if (!bInitialized || !PointCache)
	{
		return false;
	}

	EnsureInstanceCapacity(PointIndex + 1);

	if (PointCache->IsPointValid(PointIndex))
	{
		const FCartographPointData& Point = PointCache->GetPoint(PointIndex);
		UpdateInstanceTransform(PointIndex, FCartographBuildingMarkerPointCache::MakeInstanceTransform(Point, UnitQuadSizeCm), false, true, true);
		PushCustomPrimitiveDataForPoint(PointIndex, Point);
	}
	else
	{
		RemovePointInstance(PointIndex);
	}

	UpdateBounds();
	return true;
}


void UCartographBuildingMarkerComponent::EnsureInstanceCapacity(int32 RequiredCapacity)
{
	if (RequiredCapacity <= 0)
	{
		return;
	}

	const int32 Current = GetInstanceCount();
	if (Current >= RequiredCapacity)
	{
		return;
	}

	const FTransform DeadTransform{ FVector::ZeroVector, FRotator::ZeroRotator, FVector::ZeroVector };
	for (int32 i = Current; i < RequiredCapacity; ++i)
	{
		AddInstance(DeadTransform);
	}
}


void UCartographBuildingMarkerComponent::PushCustomPrimitiveDataForPoint(int32 InstanceIndex, const FCartographPointData& Point)
{
	FVector4 Data[CustomDataVectorCount];
	FCartographBuildingMarkerPointCache::GetCustomPrimitiveData(Point, Data);

	for (int32 k = 0; k < CustomDataVectorCount; ++k)
	{
		SetCustomPrimitiveDataVector4(GetCustomDataFloatIndex(k), Data[k], InstanceIndex);
	}
}


void UCartographBuildingMarkerComponent::OnRegister()
{
	Super::OnRegister();

	UStaticMesh* Mesh = MarkerMesh.Get();
	if (!Mesh)
	{
		Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	}
	if (Mesh && GetStaticMesh() != Mesh)
	{
		SetStaticMesh(Mesh);
	}

	if (MarkerMaterial && GetMaterial(0) != MarkerMaterial)
	{
		SetMaterial(0, MarkerMaterial);
	}
	else if (!GetMaterial(0))
	{
		// Fallback-defaulted: without a material the quads would render nothing.
		SetMaterial(0, UMaterial::GetDefaultMaterial(MD_Surface));
	}
}


FBoxSphereBounds UCartographBuildingMarkerComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	FBoxSphereBounds Bounds = Super::CalcBounds(LocalToWorld);

	// Degenerate until instances are populated; fall back to the full map bounds
	// so the component is visible/cullable from the moment it registers.
	if (Bounds.SphereRadius <= 0.0f && MapBounds.bIsValid)
	{
		Bounds = FBoxSphereBounds{ FBox{ FVector{ MapBounds.Min, 0.0f }, FVector{ MapBounds.Max, 0.0f } } };
	}

	return Bounds;
}
