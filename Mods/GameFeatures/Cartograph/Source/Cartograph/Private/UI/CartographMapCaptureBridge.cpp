#include "UI/CartographMapCaptureBridge.h"

#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/WorldContext.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Rendering/RenderingCommon.h"
#include "UObject/UObjectGlobals.h"

#include "Components/SceneCaptureComponent2D.h"
#include "UI/CartographBuildingMarkerComponent.h"

#include "CartographGameInstanceModule.h"


bool UCartographMapCaptureBridge::Initialize(const FBox2D& InMapBounds, const TSharedPtr<FCartographBuildingMarkerPointCache>& InPointCache, int32 InRenderTextureSize, UTextureRenderTarget2D* InRenderTarget, UMaterialInterface* InMarkerMaterial)
{
	if (IsValid())
	{
		return false;
	}

	PointCache = InPointCache;
	MapBounds = InMapBounds;
	MarkerMaterial = InMarkerMaterial;

	if (!PointCache.IsValid() || !MapBounds.bIsValid)
	{
		CARTO_LOG_ERROR("Map capture bridge initialized with invalid point cache or bounds");
		return false;
	}

	CreateRenderTarget(InRenderTextureSize, InRenderTextureSize, InRenderTarget);
	if (!RenderTarget)
	{
		CARTO_LOG_ERROR("Failed to create map render target");
		return false;
	}

	if (!CreateOrphanWorld())
	{
		CARTO_LOG_ERROR("Failed to create orphan world");
		Shutdown();
		return false;
	}

	// Initial render so the widget has content immediately.
	Capture();

	return true;
}


void UCartographMapCaptureBridge::CreateRenderTarget(int32 Width, int32 Height, UTextureRenderTarget2D* InRenderTarget)
{
	RenderTarget = InRenderTarget;
	bOwnsRenderTarget = !InRenderTarget;
	if (!RenderTarget)
	{
		RenderTarget = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient);
	}
	if (!RenderTarget)
	{
		return;
	}

	RenderTarget->ClearColor = FLinearColor::Transparent;
	RenderTarget->InitCustomFormat(Width, Height, PF_B8G8R8A8, /*bInForceLinearGamma=*/ false);
	RenderTarget->UpdateResourceImmediate();
}


bool UCartographMapCaptureBridge::CreateOrphanWorld()
{
	if (OrphanWorld)
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Inactive, /*bInformEngineOfWorld=*/ false, TEXT("CartographCaptureWorld"));
	if (!World)
	{
		return false;
	}

	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Inactive);
	WorldContext.SetCurrentWorld(World);
	WorldContext.WorldType = EWorldType::Inactive;

	World->InitializeNewWorld(UWorld::InitializationValues()
		.AllowAudioPlayback(false)
		.CreatePhysicsScene(false)
		.RequiresHitProxies(false)
		.CreateNavigation(false)
		.CreateAISystem(false)
		.ShouldSimulatePhysics(false)
		.CreateFXSystem(false)
		.SetTransactional(false));

	OrphanWorld = World;

	FActorSpawnParameters Params;
	Params.Name = TEXT("CartographMapCaptureActor");
	Params.ObjectFlags = RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	CaptureActor = World->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!CaptureActor)
	{
		CARTO_LOG_ERROR("Failed to spawn map capture actor");
		return false;
	}

	USceneComponent* Root = NewObject<USceneComponent>(CaptureActor, TEXT("Root"), RF_Transient);
	CaptureActor->SetRootComponent(Root);
	Root->RegisterComponent();

	MarkerComponent = NewObject<UCartographBuildingMarkerComponent>(CaptureActor, TEXT("CartographMarkerComponent"), RF_Transient);
	MarkerComponent->SetupAttachment(Root);
	MarkerComponent->MarkerMaterial = MarkerMaterial;
	MarkerComponent->Initialize(PointCache, MapBounds);
	MarkerComponent->RegisterComponent();
	MarkerComponent->SyncAllFromCache();

	SceneCapture = NewObject<USceneCaptureComponent2D>(CaptureActor, TEXT("CartographSceneCapture"), RF_Transient);
	SceneCapture->SetupAttachment(Root);
	SceneCapture->TextureTarget = RenderTarget;
	SceneCapture->ProjectionType = ECameraProjectionMode::Orthographic;
	SceneCapture->OrthoWidth = MapBounds.GetSize().X;
	SceneCapture->OrthoNearClipPlane = 1.0f;
	SceneCapture->OrthoFarClipPlane = 200001.0f;
	SceneCapture->CaptureSource = SCS_FinalColorLDR;
	SceneCapture->ClearColor = FLinearColor::Transparent;
	SceneCapture->bCaptureEveryFrame = false;
	SceneCapture->bCaptureOnMovement = false;
	SceneCapture->ShowFlags.SetFog(false);
	SceneCapture->ShowFlags.SetAtmosphere(false);
	SceneCapture->ShowFlags.SetPostProcessing(false);
	SceneCapture->ShowOnlyComponents.Add(MarkerComponent);

	// Aim straight down at the marker plane (Z = 0). The orthographic frustum is
	// tuned so the near/far planes bracket the whole map height.
	const FVector2D Center = MapBounds.GetCenter();
	SceneCapture->SetRelativeLocationAndRotation(FVector{ Center.X, Center.Y, 100000.0f }, FRotator{ -90.0f, 0.0f, 0.0f });
	SceneCapture->RegisterComponent();

	return true;
}


void UCartographMapCaptureBridge::Capture()
{
	if (IsValid())
	{
		SceneCapture->CaptureScene();
	}
}


void UCartographMapCaptureBridge::SyncAllFromCache()
{
	if (MarkerComponent)
	{
		MarkerComponent->SyncAllFromCache();
	}
}


void UCartographMapCaptureBridge::SyncCells(TArrayView<const FIntPoint> Cells)
{
	if (MarkerComponent)
	{
		MarkerComponent->SyncCells(Cells);
	}
}


void UCartographMapCaptureBridge::SyncPoints(TArrayView<const int32> PointIndices)
{
	if (MarkerComponent)
	{
		MarkerComponent->SyncPoints(PointIndices);
	}
}


bool UCartographMapCaptureBridge::AddPointInstance(int32 PointIndex)
{
	return MarkerComponent && MarkerComponent->AddPointInstance(PointIndex);
}


bool UCartographMapCaptureBridge::RemovePointInstance(int32 PointIndex)
{
	return MarkerComponent && MarkerComponent->RemovePointInstance(PointIndex);
}


bool UCartographMapCaptureBridge::UpdatePointInstance(int32 PointIndex)
{
	return MarkerComponent && MarkerComponent->UpdatePointInstance(PointIndex);
}


void UCartographMapCaptureBridge::Shutdown()
{
	// Clear the persistent target so the widget doesn't show stale data.
	if (RenderTarget)
	{
		if (bOwnsRenderTarget)
		{
			UKismetRenderingLibrary::ClearRenderTarget2D(this, RenderTarget, FLinearColor::Transparent);
			RenderTarget->ReleaseResource();
			RenderTarget->MarkAsGarbage();
		}
		RenderTarget = nullptr;
	}
	bOwnsRenderTarget = false;

	SceneCapture = nullptr;
	MarkerComponent = nullptr;

	if (UWorld* World = OrphanWorld.Get())
	{
		if (CaptureActor)
		{
			World->DestroyActor(CaptureActor);
			CaptureActor = nullptr;
		}

		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		OrphanWorld = nullptr;
	}

	PointCache.Reset();

	// Let the render thread fully release the scene before anything is collected.
	FlushRenderingCommands();

	// Force GC so the render target, world, and scene resources are reclaimed now.
	CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
}
